#include "TestEngine.h"
#include "BinaryData.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeManager.h"

namespace
{
using wwd::pack::Pack;

/** Packs from strangers (docs/systems/graphics.md "Packs"): each row of its table, and that a refused one changes nothing. */
class PackTest final : public juce::UnitTest
{
public:
    PackTest() : UnitTest ("Theme: packs", "WorldsWorstDAW") {}

    juce::File folder;

    static juce::MemoryBlock bytes (const juce::String& s) { return { s.toRawUTF8(), s.getNumBytesAsUTF8() }; }

    using Files = std::vector<std::pair<juce::String, juce::MemoryBlock>>;
    juce::File zip (const juce::String& called, const Files& files)
    {
        juce::ZipFile::Builder b;
        for (const auto& [path, data] : files)
            b.addEntry (new juce::MemoryInputStream (data, true), 9, path, juce::Time (2000, 0, 1, 0, 0));
        const auto file = folder.getChildFile (called);
        file.deleteFile();
        juce::FileOutputStream out (file);
        b.writeToStream (out, nullptr);
        return file;
    }

    /** A font no computer has: Inter, called something else. */
    static juce::MemoryBlock font()
    {
        juce::MemoryBlock data (BinaryData::InterRegular_ttf, (size_t) BinaryData::InterRegular_ttfSize);
        auto* d = static_cast<char*> (data.getData());
        for (size_t i = 0; i + 10 <= data.getSize(); ++i)
            if (std::memcmp (d + i, "\0I\0n\0t\0e\0r", 10) == 0)
                d[i + 1] = 'W';
        return data;
    }

    void refused (const juce::File& file, const juce::String& word)
    {
        Pack p;
        p.about.name = "before";
        const auto problem = wwd::pack::open (file, p);
        expect (problem.containsIgnoreCase (word), file.getFileName() + ": \"" + problem + "\"");
        expect (p.looks.empty() && p.about.name.isEmpty());
    }

    void runTest() override
    {
        folder = wwd::test::scratchFolder ("pack-test");
        folder.createDirectory();
        const juce::String mark = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 16 16"><path d="M0 0H8V2H2V8H0Z"/></svg>)";
        const auto night = bytes ("theme \"Night\" from \"Deep\"\ntext.font: \"Wnter\"\ncard.marks: mark(\"corner.svg\")\n");
        const auto deep = bytes ("theme \"Deep\" from \"Lava\"\ncorners: 3\n");
        const auto about = bytes ("name: Night Bus\nby: Ann\nversion: 2\nlicence: CC0\nabout: Late and blue\n");
        const Files good { { "pack.txt", about }, { "Night.look", night }, { "Deep.look", deep }, { "fonts/Wnter.ttf", font() }, { "marks/corner.svg", bytes (mark) }, { "LICENSE", bytes ("Do as you like") } };

        beginTest ("A pack is read whole, and what isn't part of a theme is named and left out");
        auto files = good;
        files.insert (files.end(), { { "run.exe", bytes ("MZ") }, { "stuff/theme.look.js", bytes ("alert()") }, { "photo.png", bytes ("x") }, { "__MACOSX/._Night.look", bytes ("x") },
                                     { "fonts/bad.ttf", bytes ("this is not a font at all") }, { "marks/bad.svg", bytes ("<svg><image href=\"c:/x.png\"/></svg>") } });
        Pack p;
        expectEquals (wwd::pack::open (zip ("good.lookpack", files), p), juce::String());
        expectEquals (p.about.name + "|" + p.about.credit() + "|" + p.about.line, juce::String ("Night Bus|by Ann, version 2, CC0|Late and blue"));
        expect (p.looks.size() == 2 && p.fonts.size() == 1 && p.marks.size() == 1 && p.licences.size() == 1);
        expectEquals (p.leftOut.joinIntoString ("|"), juce::String ("run.exe|theme.look.js|photo.png"));
        expectEquals (p.broken.joinIntoString ("|"), juce::String ("bad.ttf|bad.svg"));

        beginTest ("Broken files, and ones that would do harm, are refused in words");
        for (const auto* path : { "../evil.look", "a/../../evil.look", "/evil.look", "C:/evil.look", "..\\evil.look", "\\\\there\\share\\evil.look", "a.look:hidden" })
        {
            auto bad = good;
            bad.push_back ({ path, deep });
            refused (zip ("climbs.lookpack", bad), "outside");
        }
        const auto write = [this] (const juce::String& called, const juce::MemoryBlock& data)
        {
            const auto f = folder.getChildFile (called);
            f.replaceWithData (data.getData(), data.getSize());
            return f;
        };
        refused (write ("text.lookpack", bytes ("hello there")), "isn't a theme pack");
        refused (write ("empty.lookpack", {}), "empty");
        refused (folder.getChildFile ("not there.lookpack"), "empty");
        refused (zip ("no look.zip", { { "a.txt", bytes ("x") } }), "no theme");
        juce::MemoryBlock whole;
        zip ("whole.lookpack", good).loadFileAsData (whole);
        refused (write ("cut.lookpack", { whole.getData(), whole.getSize() / 2 }), "cut short");
        juce::MemoryBlock bomb;
        bomb.setSize ((size_t) 60 * 1024 * 1024, true);
        const auto packed = zip ("bomb.lookpack", { { "a.look", deep }, { "fonts/big.ttf", bomb } });
        expect (packed.getSize() < 1024 * 1024);
        refused (packed, "50 MB");
        // The same, saying in its list that it's small.
        juce::MemoryBlock liar;
        packed.loadFileAsData (liar);
        auto* d = static_cast<juce::uint8*> (liar.getData());
        int told = 0;
        for (size_t i = 0; i + 46 < liar.getSize(); ++i)
            if (std::memcmp (d + i, "PK\1\2", 4) == 0 && juce::ByteOrder::littleEndianInt (d + i + 24) == bomb.getSize())
            {
                std::memset (d + i + 24, 0, 4);
                d[i + 24] = 100;
                ++told;
            }
        expectEquals (told, 1);
        expectEquals (wwd::pack::open (write ("liar.lookpack", liar), p), juce::String());
        expect (p.fonts.empty() && p.broken.joinIntoString ("|") == "big.ttf", "never more than it says");
        Files many { { "a.look", deep } };
        for (int i = 0; i < 500; ++i)
            many.push_back ({ juce::String (i) + ".txt", bytes ("x") });
        refused (zip ("many.lookpack", many), "500");
        Files looks;
        for (int i = 0; i < 25; ++i)
            looks.push_back ({ juce::String (i) + ".look", deep });
        refused (zip ("looks.lookpack", looks), "24 themes");
        const auto long1 = bytes ("theme \"Long\"\n" + juce::String::repeatedString ("// more\n", 140000));
        refused (zip ("long.lookpack", { { "a.look", long1 } }), "256 KB");
        refused (write ("long.look", long1), "256 KB");
        refused (write ("picture.look", { "\x89PNG\r\n\x1a\n\xff\xfe", 10 }), "text file");

        beginTest ("A file of strange text doesn't bring the app down");
        for (const auto& text : { "theme \"Deep\"\ncorners: " + juce::String::repeatedString ("(", 200000), "corners: " + juce::String::repeatedString ("-", 200000),
                                  juce::String::repeatedString ("in tracks { ", 20000), juce::String ("theme \"\nlet a = a\ncorners: a\nbackground: mix(#zz") })
        {
            Pack strange;
            expectEquals (wwd::pack::open (write ("strange.look", bytes (text)), strange), juce::String());
            wwd::look::Look look ({ wwd::look::shipped().front(), wwd::look::read (strange.looks.front().data.toString()) });
            expect (! look.problems().back().empty());
            wwd::look::paint (look);
        }

        beginTest ("A mark gives its shapes and nothing else");
        {
            const auto shared = wwd::pack::cleanMark ("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 16 16\" export-filename=\"/home/ann/x.png\"><!-- ann --><metadata>ann</metadata><path id=\"ann\" d=\"M0 0H8V2Z\"/></svg>");
            expect (! shared.contains ("ann") && wwd::pack::shapesOf (shared) != nullptr, shared);
        }
        const auto shapes = [] (const juce::String& svg) { return wwd::pack::shapesOf (svg); };
        expect (shapes (mark) != nullptr);
        const auto with = shapes (R"(<!DOCTYPE svg PUBLIC "a" "b"><svg viewBox="0 0 16 16"><script>x</script><style>a{}</style><image href="file:///c:/x.png" width="99" height="99"/><use href="#a"/><g><path d="M0 0H8V2H2V8H0Z"/></g></svg>)");
        expect (with != nullptr && with->getOutlineAsPath().getBounds() == shapes (mark)->getOutlineAsPath().getBounds());
        expect (shapes ("<svg><image href=\"x\"/></svg>") == nullptr && shapes ("not one") == nullptr);
        expect (shapes ("<svg>" + juce::String::repeatedString ("<g>", 20000)) == nullptr);

        packs (good);
        folder.deleteRecursively();
    }

    void packs (const Files& good)
    {
        const auto settings = folder.getChildFile ("settings");
        const auto count = [&settings] { return settings.getChildFile ("themes").findChildFiles (juce::File::findFiles, true).size(); };
        wwd::AppPropertyStorage storage { settings };
        const auto themes = settings.getChildFile ("themes");
        themes.createDirectory();
        themes.getChildFile ("Deep.look").replaceWithText ("theme \"Deep\"\ncorners: 28\n");   // one of yours with a name the pack uses
        const auto file = zip ("night.lookpack", good);
        {
            wwd::ThemeManager manager (storage);
            manager.selectTheme ("Porcelain");
            const auto before = manager.themeNames();
            const auto had = count();

            beginTest ("A refused pack says so and changes nothing");
            auto bad = good;
            bad.push_back ({ "../x.look", bytes ("theme \"X\"") });
            expect (manager.offerPack (zip ("bad.lookpack", bad)).contains ("bad.lookpack"));
            expect (! manager.offered().has_value() && manager.themeNames() == before && count() == had && manager.getSelectedTheme() == "Porcelain");

            beginTest ("On offer it can be tried, and letting it go leaves nothing");
            expectEquals (manager.offerPack (file), juce::String());
            expectEquals (manager.offered()->themes.joinIntoString ("|"), juce::String ("Deep (2)|Night"));
            expectEquals (manager.getSelectedTheme(), juce::String ("Porcelain"));
            expect (manager.notesOn ("Night").joinIntoString ("|").contains ("Drawing cost") && ! manager.notesOn ("Night").joinIntoString ("|").contains ("Won't work"),
                    manager.notesOn ("Night").joinIntoString ("|"));
            manager.tryOffered ("Night");
            expectEquals (manager.getSelectedTheme(), juce::String ("Night"));
            expectEquals (manager.getTheme().material (wwd::MaterialRole::panel).radius, 3.0f, "from the pack's Deep, not yours");
            expect (manager.saveAs ("Mine").contains ("trying"));
            manager.set ("corners", "9");
            manager.declineOffered();
            expectEquals (manager.getSelectedTheme(), juce::String ("Porcelain"));
            expect (manager.themeNames() == before && count() == had && ! manager.hasChanges ("Night"));
            expect (! wwd::fonts::find ("Wnter").has_value());

            beginTest ("Installed, it wears its own fonts, marks and themes");
            expectEquals (manager.offerPack (file), juce::String());
            expectEquals (manager.installOffered(), juce::String());
            manager.selectTheme ("Night");
            const auto& t = manager.getTheme();
            expectEquals (t.type.fonts.ui.name, juce::String ("Wnter"));
            const auto& marks = t.material (wwd::MaterialRole::card).decals;
            expect (marks.has_value() && marks->kind == "path");
            expect (manager.getResolved().problems.isEmpty(), manager.getResolved().problems.joinIntoString ("; "));
            expect (manager.packOf ("Night") != nullptr && manager.packOf ("Night")->by == "Ann" && manager.packOf ("Deep") == nullptr);
            expect (themes.getChildFile ("packs/Night Bus/fonts/Wnter.ttf").existsAsFile() && ! themes.getChildFile ("trying").exists());
            manager.set ("corners", "7");
            expect (manager.save().contains ("Save as") && ! manager.canWriteTheme());

            beginTest ("A newer version takes its place, and your changes stay");
            auto newer = good;
            newer[0].second = bytes ("name: Night Bus\nversion: 3\n");
            newer[1].second = bytes ("theme \"Night\"\ncard.marks: mark(\"../../../../secret.svg\")\nnosuch.thing: 4\ntext.font: \"No Such Font\"\n");
            expectEquals (manager.offerPack (zip ("newer.lookpack", newer)), juce::String());
            expect (manager.offered()->replaces.has_value() && manager.offered()->replaces->version == "2");
            const auto notes = manager.notesOn ("Night").joinIntoString ("|");
            expect (notes.contains ("Won't work here: Line 3") && notes.contains ("No Such Font") && notes.contains ("secret.svg"), notes);
            manager.tryOffered ("Night");
            manager.set ("corners", "21");
            manager.declineOffered();
            expectEquals (manager.getTheme().material (wwd::MaterialRole::panel).radius, 7.0f, "what you changed while trying it goes, what you had stays");
            expectEquals (manager.offerPack (folder.getChildFile ("newer.lookpack")), juce::String());
            expectEquals (manager.installOffered(), juce::String());
            expectEquals (manager.packOf ("Night")->version, juce::String ("3"));
            expect (manager.getTheme().material (wwd::MaterialRole::panel).radius == 7.0f && manager.hasChanges ("Night"));
            expectEquals (manager.offerPack (folder.getChildFile ("newer.lookpack")), juce::String());
            manager.set ("corners", "8");
            manager.declineOffered();
            manager.reload();
            expectEquals (manager.getTheme().material (wwd::MaterialRole::panel).radius, 8.0f, "changed while on offer but not tried: it's yours");
            manager.dropChanges();

            beginTest ("A newcomer's names give way, whatever the packs are called");
            expectEquals (manager.offerPack (zip ("a.lookpack", { { "pack.txt", bytes ("name: AAA") }, { "Night.look", bytes ("theme \"Night\"\ncorners: 1\n") } })), juce::String());
            expectEquals (manager.installOffered(), juce::String());
            expectEquals (manager.packOf ("Night")->name + "|" + manager.packOf ("Night (2)")->name, juce::String ("Night Bus|AAA"));
            expectEquals (manager.getSelectedTheme(), juce::String ("Night (2)"));
            manager.deleteSelected();

            beginTest ("Shared, it comes out as it went in");
            expectEquals (manager.offerPack (file), juce::String());
            expectEquals (manager.installOffered(), juce::String());
            manager.selectTheme ("Night");
            expectEquals (manager.saveAs ("Mine"), juce::String());
            manager.set ("text.size", "110%");
            manager.reload();
            Pack mine;
            juce::StringArray notesOn;
            expectEquals (manager.packSelected (mine, notesOn), juce::String());
            expect (mine.looks.size() == 3 && mine.fonts.size() == 1 && mine.marks.size() == 1 && mine.licences.size() == 1);
            expect (notesOn.joinIntoString ("|").contains ("licence"), notesOn.joinIntoString ("|"));
            mine.about.by = "Me";
            const auto out = folder.getChildFile ("mine.lookpack");
            expect (wwd::pack::writeFile (mine, out));
            wwd::AppPropertyStorage theirs { folder.getChildFile ("theirs") };
            wwd::ThemeManager other (theirs);
            expectEquals (other.offerPack (out), juce::String());
            expectEquals (other.installOffered(), juce::String());
            other.selectTheme ("Mine");
            expectEquals (other.getTheme().material (wwd::MaterialRole::panel).radius, 3.0f);
            expectEquals (other.getTheme().type.fonts.ui.name, juce::String ("Wnter"));
            expectEquals (other.getTheme().type.sizes.body, manager.getTheme().type.sizes.body);
            expect (other.getResolved().problems.isEmpty(), other.getResolved().problems.joinIntoString ("; "));
            manager.selectTheme ("Graphite");
            expect (manager.packSelected (mine, notesOn).contains ("comes with the app"));

            beginTest ("Deleting a theme that came in a pack takes the pack");
            manager.selectTheme ("Night");
            manager.deleteSelected();
            expectEquals (manager.getSelectedTheme(), juce::String ("Graphite"));
            expect (! manager.themeNames().contains ("Night") && ! manager.themeNames().contains ("Deep (2)") && manager.themeNames().contains ("Deep"));

            beginTest ("Closed while trying one: what you wore is back");
            manager.selectTheme ("Calm");
            expectEquals (manager.offerPack (file), juce::String());
            manager.tryOffered ("Night");
        }
        expectEquals (storage.getThemeName(), juce::String ("Calm"));
        expect (! themes.getChildFile ("trying").exists());

        // The app went away without a word while one was being tried.
        themes.getChildFile ("trying/Gone").createDirectory();
        themes.getChildFile ("replaced/Old").createDirectory();   // and while another was being replaced
        themes.getChildFile ("replaced/Old/Old.look").replaceWithText ("theme \"Old\"\n");
        settings.getChildFile ("theme-on-trial.txt").replaceWithText ("Gone");
        themes.getChildFile ("trying/before.txt").replaceWithText ("Orbit");
        storage.setThemeName ("Gone");
        {
            wwd::ThemeManager again (storage);
            expectEquals (again.getSelectedTheme(), juce::String ("Orbit"));
            expect (again.closedIn().isEmpty() && again.packOf ("Old") != nullptr);
            expect (! themes.getChildFile ("trying").exists());
        }
    }
};

PackTest packTest;
} // namespace
