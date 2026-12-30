#include "Pack.h"
#include "Fonts.h"
#include "Look.h"
#include "engine/WholeFile.h"

namespace wwd::pack
{
namespace
{
constexpr juce::int64 megabyte = 1024 * 1024;
constexpr juce::int64 mostUnpacked = 50 * megabyte, mostOfALook = 256 * 1024, mostOfText = 256 * 1024;
constexpr int mostFiles = 500, mostLooks = 24;   // each look is worked out and drawn before you say yes

enum class Kind { look, font, mark, about, licence, other };

Kind kindOf (const juce::String& name)
{
    const auto ending = name.fromLastOccurrenceOf (".", false, false).toLowerCase();
    const auto hasEnding = name.containsChar ('.');
    if (name.equalsIgnoreCase ("pack.txt"))                       return Kind::about;
    if (hasEnding && ending == "look")                            return Kind::look;
    if (hasEnding && (ending == "ttf" || ending == "otf"))        return Kind::font;
    if (hasEnding && ending == "svg")                             return Kind::mark;
    if (! hasEnding || ending == "txt" || ending == "md")
        for (const auto* word : { "licen", "ofl", "copying" })
            if (name.startsWithIgnoreCase (word))
                return Kind::licence;
    return Kind::other;
}

/** What a stranger wrote, as one short line. */
juce::String shortLine (const juce::String& text, int most)
{
    juce::String out;
    for (auto c = text.getCharPointer(); ! c.isEmpty() && out.length() < most; ++c)
    {
        // Also those that turn the direction of the text around them, so a name can't rewrite the words beside it.
        const auto turns = (*c >= 0x200e && *c <= 0x200f) || (*c >= 0x202a && *c <= 0x202e) || (*c >= 0x2066 && *c <= 0x2069);
        if (! turns)
            out += *c < 32 || *c == 127 || *c == 0x2028 || *c == 0x2029 ? juce::juce_wchar (' ') : *c;
    }
    return out.trim();
}

std::optional<juce::String> textOf (const juce::MemoryBlock& data)
{
    const auto* bytes = static_cast<const char*> (data.getData());
    if (! juce::CharPointer_UTF8::isValidString (bytes, (int) data.getSize()))
        return std::nullopt;
    return juce::String::fromUTF8 (bytes, (int) data.getSize()).replace ("\r\n", "\n").trimCharactersAtStart (juce::String::charToString (0xfeff));
}

juce::MemoryBlock bytesOf (const juce::String& text) { return { text.toRawUTF8(), text.getNumBytesAsUTF8() }; }

About read (const juce::String& text)
{
    About a;
    for (const auto& l : juce::StringArray::fromLines (text))
    {
        const auto key = l.upToFirstOccurrenceOf (":", false, false).trim().toLowerCase();
        const auto value = shortLine (l.fromFirstOccurrenceOf (":", false, false), key == "about" ? 300 : 80);
        if (key == "name")                           a.name = value;
        else if (key == "by")                        a.by = value;
        else if (key == "version")                   a.version = value;
        else if (key == "licence" || key == "license") a.licence = value;
        else if (key == "about")                     a.line = value;
    }
    return a;
}

juce::String written (const About& a)
{
    juce::String out;
    for (const auto& [key, value] : { std::pair { "name", a.name }, { "by", a.by }, { "version", a.version }, { "licence", a.licence }, { "about", a.line } })
        if (value.isNotEmpty())
            out << key << ": " << value << "\n";
    return out;
}

/** A file name both systems can have. One that `parts` has already gets a number, or is "" where its name matters. */
juce::String freeName (const std::vector<Part>& parts, const juce::String& name, bool numbered)
{
    const auto ending = name.containsChar ('.') ? name.fromLastOccurrenceOf (".", true, false) : juce::String();
    const auto base = portableName (shortLine (name.dropLastCharacters (ending.length()), 60));
    const auto isTaken = [&] (const juce::String& n) { return std::any_of (parts.begin(), parts.end(), [&] (const Part& p) { return p.name.equalsIgnoreCase (n); }); };
    if (! isTaken (base + ending))
        return base + ending;
    int n = 2;
    while (isTaken (base + " " + juce::String (n) + ending))
        ++n;
    return numbered ? base + " " + juce::String (n) + ending : juce::String();
}

/** Puts one file where it belongs. "" or why the whole pack is refused. */
juce::String add (Pack& pack, const juce::String& name, juce::MemoryBlock data)
{
    const auto kind = kindOf (name);
    const auto shown = shortLine (name, 60);
    const auto size = (juce::int64) data.getSize();
    if (kind == Kind::look && size > mostOfALook)
        return "\"" + shown + "\" in it is over 256 KB, far more than a theme needs.";
    if (kind != Kind::font && kind != Kind::look && size > mostOfText)
    {
        pack.broken.add (shown);
        return {};
    }
    auto& parts = kind == Kind::look ? pack.looks : kind == Kind::font ? pack.fonts : kind == Kind::mark ? pack.marks : pack.licences;
    const auto clean = kind == Kind::about ? juce::String() : freeName (parts, name, kind != Kind::mark);
    if (kind == Kind::font)
    {
        if (clean.isEmpty() || fonts::nameIn (data).isEmpty())
            pack.broken.add (shown);
        else
            parts.push_back ({ clean, std::move (data) });
        return {};
    }
    const auto text = textOf (data);
    if (! text.has_value() || (kind != Kind::about && clean.isEmpty()) || (kind == Kind::mark && shapesOf (*text) == nullptr))
        pack.broken.add (shown);
    else if (kind == Kind::about)
        pack.about = read (*text);
    else if (kind == Kind::look)
    {
        const auto said = shortLine (look::read (*text).name, 60);
        parts.push_back ({ clean, bytesOf (look::titled (*text, said.isNotEmpty() ? said : clean.upToLastOccurrenceOf (".", false, false), {})) });
        if (parts.size() > (size_t) mostLooks)
            return "It has more than " + juce::String (mostLooks) + " themes in it.";
    }
    else
        parts.push_back ({ clean, std::move (data) });
    return {};
}

juce::String readZip (const juce::File& file, Pack& pack)
{
    // DRAFT wording, all of it
    const juce::String cutShort = "The file is damaged or cut short. Try getting it again.";
    juce::ZipFile zip (file);
    if (zip.getNumEntries() == 0)
        return cutShort;
    if (zip.getNumEntries() > mostFiles)
        return "It has more than " + juce::String (mostFiles) + " files in it, far more than a theme needs.";

    // The whole list first, so nothing is unpacked from one that's refused.
    juce::int64 total = 0;
    for (int i = 0; i < zip.getNumEntries(); ++i)
    {
        const auto& e = *zip.getEntry (i);
        const auto path = e.filename.replaceCharacter ('\\', '/');
        if (path.startsWithChar ('/') || path.containsChar (':') || juce::StringArray::fromTokens (path, "/", {}).contains (".."))
            return "A file in it asks to be put outside the theme's folder (" + shortLine (path, 80) + "). A theme never needs that.";
        total += e.uncompressedSize;
    }
    if (total > mostUnpacked)
        return "Unpacked, it's over 50 MB, far more than a theme needs.";

    for (int i = 0; i < zip.getNumEntries(); ++i)
    {
        const auto& e = *zip.getEntry (i);
        const auto path = e.filename.replaceCharacter ('\\', '/');
        const auto name = path.fromLastOccurrenceOf ("/", false, false);
        if (name.isEmpty() || path.startsWith ("__MACOSX/") || name == ".DS_Store")   // a folder, or what a Mac adds to every zip
            continue;
        if (e.isSymbolicLink || kindOf (name) == Kind::other)
        {
            pack.leftOut.add (shortLine (name, 60));
            continue;
        }
        juce::MemoryBlock data;
        const std::unique_ptr<juce::InputStream> in (zip.createStreamForEntry (i));
        // It says how large it is; never read more than that, whatever comes out.
        if (in == nullptr || in->readIntoMemoryBlock (data, (juce::pointer_sized_int) e.uncompressedSize + 1) != (size_t) e.uncompressedSize)
            return cutShort;
        if (const auto problem = add (pack, name, std::move (data)); problem.isNotEmpty())
            return problem;
    }
    return pack.looks.empty() ? "There's no theme in it: a pack has at least one .look file." : juce::String();
}

/** Every file of a pack with its place in it. */
std::vector<std::pair<juce::String, juce::MemoryBlock>> filesOf (const Pack& p)
{
    std::vector<std::pair<juce::String, juce::MemoryBlock>> out { { "pack.txt", bytesOf (written (p.about)) } };
    for (const auto& [place, parts] : { std::pair { "", &p.looks }, { "fonts/", &p.fonts }, { "marks/", &p.marks }, { "", &p.licences } })
        for (const auto& part : *parts)
            out.emplace_back (place + part.name, part.data);
    return out;
}
} // namespace

//==============================================================================
juce::String About::credit() const
{
    juce::StringArray out;
    if (by.isNotEmpty())      out.add ("by " + by);
    if (version.isNotEmpty()) out.add ("version " + version);
    if (licence.isNotEmpty()) out.add (licence);
    return out.joinIntoString (", ");
}

bool isLicence (const juce::String& fileName) { return kindOf (fileName) == Kind::licence; }
bool isPack (const juce::File& file) { return file.hasFileExtension ("lookpack;zip;look"); }

juce::String open (const juce::File& file, Pack& out)
{
    out = {};
    Pack pack;
    juce::String problem;
    char start[4] = {};
    if (juce::FileInputStream in (file); ! in.openedOk() || in.read (start, 4) != 4)
        problem = "The file is empty or can't be read.";
    else if (juce::ByteOrder::littleEndianInt (start) == 0x04034b50)
        problem = file.getSize() > mostUnpacked ? "It's over 50 MB, far more than a theme needs." : readZip (file, pack);
    else if (! file.hasFileExtension ("look"))
        problem = "It isn't a theme pack.";
    else if (juce::MemoryBlock data; file.getSize() > mostOfALook)
        problem = "It's over 256 KB, far more than a theme needs.";
    else if (! file.loadFileAsData (data))
        problem = "The file can't be read.";
    else
    {
        problem = add (pack, file.getFileName(), std::move (data));
        if (problem.isEmpty() && pack.looks.empty())
            problem = "It isn't a theme: a theme is a text file.";
    }
    if (problem.isNotEmpty())
        return problem;

    // What pack.txt leaves unsaid, the first theme may say.
    const auto first = look::read (*textOf (pack.looks.front().data));
    auto& a = pack.about;
    if (a.name.isEmpty())    a.name = pack.looks.size() == 1 ? first.name : shortLine (file.getFileNameWithoutExtension(), 60);
    if (a.by.isEmpty())      a.by = shortLine (first.by, 80);
    if (a.version.isEmpty()) a.version = shortLine (first.version, 80);
    if (a.licence.isEmpty()) a.licence = shortLine (first.licence, 80);
    out = std::move (pack);
    return {};
}

bool writeFile (const Pack& pack, const juce::File& file)
{
    juce::ZipFile::Builder zip;
    for (const auto& [path, data] : filesOf (pack))   // no dates: they're nobody's business
        zip.addEntry (new juce::MemoryInputStream (data, true), 9, path, juce::Time (2000, 0, 1, 0, 0));
    return writeWhole (file, [&] (juce::OutputStream& out) { return zip.writeToStream (out, nullptr); });
}

bool writeFolder (const Pack& pack, const juce::File& folder)
{
    for (const auto& [path, data] : filesOf (pack))
    {
        const auto file = folder.getChildFile (path);
        if (! file.getParentDirectory().createDirectory().wasOk() || ! writeWhole (file, [&d = data] (juce::OutputStream& out) { return out.write (d.getData(), d.getSize()); }))
            return false;
    }
    return true;
}

About readAbout (const juce::File& folder)
{
    auto a = read (folder.getChildFile ("pack.txt").loadFileAsString());
    if (a.name.isEmpty())
        a.name = folder.getFileName();
    return a;
}

//==============================================================================
static std::unique_ptr<juce::XmlElement> shapesIn (const juce::String& svg)
{
    // From the drawing itself, so nothing declared before it counts. Few enough parts that none can be nested deep.
    const auto start = svg.indexOf ("<svg");
    int parts = 0;
    for (auto c = svg.getCharPointer(); ! c.isEmpty(); ++c)
        parts += *c == '<';
    if (start < 0 || parts > 1000 || svg.length() > mostOfText)
        return nullptr;
    auto xml = juce::parseXML (svg.substring (start));
    if (xml == nullptr)
        return nullptr;

    static const juce::StringArray shapes { "path", "rect", "circle", "ellipse", "line", "polyline", "polygon" };
    static const juce::StringArray said { "viewBox", "preserveAspectRatio", "width", "height", "x", "y", "x1", "y1", "x2", "y2", "cx", "cy", "r", "rx", "ry", "points",
                                          "d", "transform", "style", "fill", "fill-rule", "stroke", "stroke-width", "stroke-linecap", "stroke-linejoin" };
    bool any = false;
    const std::function<void (juce::XmlElement&)> clean = [&] (juce::XmlElement& e)
    {
        for (int i = e.getNumAttributes(); --i >= 0;)
            if (const auto name = e.getAttributeName (i); ! said.contains (name) || e.getAttributeValue (i).containsIgnoreCase ("url"))
                e.removeAttribute (name);
        for (auto* child = e.getFirstChildElement(); child != nullptr;)
        {
            auto* next = child->getNextElement();
            const auto isShape = shapes.contains (child->getTagName());
            if (isShape || child->hasTagName ("g"))
                clean (*child);
            else
                e.removeChildElement (child, true);
            any = any || isShape;
            child = next;
        }
    };
    clean (*xml);
    return any ? std::move (xml) : nullptr;
}

std::unique_ptr<juce::Drawable> shapesOf (const juce::String& svg)
{
    const auto xml = shapesIn (svg);
    return xml != nullptr ? juce::Drawable::createFromSVG (*xml) : nullptr;
}

juce::String cleanMark (const juce::String& svg)
{
    const auto xml = shapesIn (svg);
    if (xml == nullptr)
        return {};
    if (! xml->hasAttribute ("xmlns"))
        xml->setAttribute ("xmlns", "http://www.w3.org/2000/svg");   // so other programs open it too
    return xml->toString (juce::XmlElement::TextFormat().withoutHeader());
}

bool isRestricted (const juce::MemoryBlock& font)
{
    // The OS/2 table's fsType: 2 alone is "restricted licence embedding".
    const auto* d = static_cast<const juce::uint8*> (font.getData());
    const auto size = font.getSize();
    if (size < 12)
        return false;
    const auto tables = (size_t) juce::ByteOrder::bigEndianShort (d + 4);
    for (size_t i = 0; i < tables && 12 + (i + 1) * 16 <= size; ++i)
        if (const auto* t = d + 12 + i * 16; std::memcmp (t, "OS/2", 4) == 0)
        {
            const auto at = (size_t) juce::ByteOrder::bigEndianInt (t + 8);
            return at < size && size - at >= 10 && (juce::ByteOrder::bigEndianShort (d + at + 8) & 0xf) == 2;
        }
    return false;
}
} // namespace wwd::pack
