#pragma once

#include <juce_core/juce_core.h>

#include <algorithm>

namespace wwd
{
/** `"fill"_id`: a name in a theme's JSON, made once. juce::Identifier ("fill") looks the name up in the
    app's whole table of names, and a theme asks thousands of times. */
template <size_t n>
struct NameText
{
    char text[n] {};
    constexpr NameText (const char (&s)[n]) { std::copy_n (s, n, text); }
};

template <NameText name>
const juce::Identifier& operator""_id()
{
    static const juce::Identifier id (name.text);
    return id;
}
} // namespace wwd
