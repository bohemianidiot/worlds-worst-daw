#include "Shortcuts.h"
#include "DragFeel.h"

namespace wwd
{
juce::String keyText (const juce::KeyPress& key)
{
    auto text = key.getTextDescriptionWithIcons();
    if (commandKey() == "Ctrl")
        return text;   // not a Mac
    for (const auto& [code, arrow] : { std::pair (juce::KeyPress::homeKey, "Left"), std::pair (juce::KeyPress::endKey, "Right"),
                                       std::pair (juce::KeyPress::pageUpKey, "Up"), std::pair (juce::KeyPress::pageDownKey, "Down") })
        if (key.isKeyCode (code))
            text << " (Fn+" << arrow << ")";
    return text;
}

juce::Array<juce::KeyPress> Shortcuts::keysOf (const juce::String& id) const
{
    if (const auto it = changed.find (id); it != changed.end())
        return it->second;
    const auto* action = findAction (id);
    return action != nullptr ? action->keys : juce::Array<juce::KeyPress>();
}

juce::String Shortcuts::ownerOf (const juce::KeyPress& key) const
{
    for (const auto& a : allActions())
        if (keysOf (a.id).contains (key))
            return a.id;
    return {};
}

void Shortcuts::set (const juce::String& id, juce::Array<juce::KeyPress> keys)
{
    if (const auto* action = findAction (id); action != nullptr && keys == action->keys)
        changed.erase (id);
    else
        changed[id] = std::move (keys);
}

juce::String Shortcuts::assign (const juce::String& id, const juce::KeyPress& key, bool beside)
{
    if (! canUse (key) || findAction (id) == nullptr)
        return {};
    const auto loser = ownerOf (key);
    if (loser.isNotEmpty() && loser != id)
    {
        auto keys = keysOf (loser);
        keys.removeAllInstancesOf (key);
        set (loser, keys);
    }
    auto keys = beside ? keysOf (id) : juce::Array<juce::KeyPress>();
    keys.addIfNotAlreadyThere (key);
    set (id, keys);
    sendChangeMessage();
    return loser != id ? loser : juce::String();
}

void Shortcuts::removeKey (const juce::String& id, const juce::KeyPress& key)
{
    auto keys = keysOf (id);
    keys.removeAllInstancesOf (key);
    set (id, keys);
    sendChangeMessage();
}

void Shortcuts::reset (const juce::String& id)
{
    const auto* action = findAction (id);
    if (action == nullptr)
        return;
    changed.erase (id);
    for (const auto& key : action->keys)
        for (const auto& other : allActions())
            if (auto keys = keysOf (other.id); other.id != id && keys.contains (key))
            {
                keys.removeAllInstancesOf (key);
                set (other.id, keys);
            }
    sendChangeMessage();
}

void Shortcuts::resetAll()
{
    changed.clear();
    sendChangeMessage();
}

bool Shortcuts::canUse (const juce::KeyPress& key)
{
    return key.isValid() && key.getKeyCode() != juce::KeyPress::escapeKey;
}

juce::String Shortcuts::toText() const
{
    juce::XmlElement xml ("SHORTCUTS");
    for (const auto& [id, keys] : changed)
    {
        auto* action = xml.createNewChildElement ("ACTION");
        action->setAttribute ("name", id);
        for (const auto& key : keys)
            action->createNewChildElement ("KEY")->setAttribute ("key", key.getTextDescription());
    }
    return changed.empty() ? juce::String() : xml.toString (juce::XmlElement::TextFormat().singleLine());
}

void Shortcuts::fromText (const juce::String& text)
{
    changed.clear();
    if (const auto xml = juce::parseXML (text))
        for (const auto* action : xml->getChildWithTagNameIterator ("ACTION"))
            if (const auto id = action->getStringAttribute ("name"); findAction (id) != nullptr)
            {
                juce::Array<juce::KeyPress> keys;
                for (const auto* k : action->getChildWithTagNameIterator ("KEY"))
                    if (const auto key = juce::KeyPress::createFromDescription (k->getStringAttribute ("key")); canUse (key))
                        keys.addIfNotAlreadyThere (key);
                set (id, keys);
            }
    // A default added since the user gave its key to something else: theirs keeps it.
    for (const auto& [id, keys] : std::map (changed))
        for (const auto& key : keys)
            for (const auto& other : allActions())
                if (! changed.contains (other.id) && other.keys.contains (key))
                {
                    auto left = other.keys;
                    left.removeAllInstancesOf (key);
                    set (other.id, left);
                }
    sendChangeMessage();
}
} // namespace wwd
