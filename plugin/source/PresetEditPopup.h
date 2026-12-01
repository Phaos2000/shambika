#pragma once

#include "PresetSort.h"
#include <array>

namespace ambika_plugin::preset_edit
{
    struct Draft
    {
        PresetInfo original;
        std::array<juce::String, 3> values;
        int field = 0;
        int caret = 0;
        bool allSelected = false;
        juce::String error;

        void begin (const PresetInfo& info)
        {
            original = info;
            values = { info.name,
                       preset_sort::soundTags (info).joinIntoString (", "),
                       info.author };
            error.clear();
            focus (0);
        }

        void focus (int index)
        {
            field = index;
            caret = values[(size_t) field].length();
            allSelected = true;
        }

        juce::StringArray tags() const
        {
            auto result = juce::StringArray::fromTokens (values[1], ",", "");
            result.trim();
            result.removeEmptyStrings();
            result.removeDuplicates (true);
            result.removeString ("Factory", true);
            result.removeString ("Ambika", true);
            result.removeString ("Multi", true);
            return result;
        }

        void toggle (const juce::String& tag)
        {
            auto result = tags();
            if (result.contains (tag, true))
                result.removeString (tag, true);
            else
                result.add (tag);

            values[1] = result.joinIntoString (", ");
            field = 1;
            caret = values[1].length();
            allSelected = false;
            error.clear();
        }

        juce::String shown (int index, int columns) const
        {
            auto text = values[(size_t) index];

            if (index == field)
                text = text.substring (0, caret) + "_" + text.substring (caret);

            if (text.length() <= columns)
                return text;

            const int start = index == field
                ? juce::jlimit (0, text.length() - columns, caret - columns + 1)
                : 0;

            return text.substring (start, start + columns);
        }

        void insert (juce::String text)
        {
            auto& value = values[(size_t) field];
            if (allSelected)
            {
                value.clear();
                caret = 0;
                allSelected = false;
            }

            const int limit = field == 0
                ? juce::jmax (16, original.name.length())
                : field == 1 ? 256 : 64;

            text = text.replaceCharacters ("\r\n", "  ");
            text = text.substring (0, juce::jmax (0, limit - value.length()));

            value = value.substring (0, caret) + text + value.substring (caret);
            caret += text.length();
            error.clear();
        }

        void key (const juce::KeyPress& k)
        {
            if (k == juce::KeyPress::tabKey)
            {
                focus ((field + (k.getModifiers().isShiftDown() ? 2 : 1)) % 3);
                return;
            }

            auto& value = values[(size_t) field];

            if (k.getModifiers().isCommandDown())
            {
                const auto ch = juce::String::charToString (
                    k.getTextCharacter()).toLowerCase();
                const int code = k.getKeyCode();

                if (ch == "a" || code == 'A' || code == 'a')
                    allSelected = true;
                else if (ch == "v" || code == 'V' || code == 'v')
                    insert (juce::SystemClipboard::getTextFromClipboard());
                else if (ch == "c" || code == 'C' || code == 'c')
                    juce::SystemClipboard::copyTextToClipboard (value);
                else if (ch == "x" || code == 'X' || code == 'x')
                {
                    juce::SystemClipboard::copyTextToClipboard (value);
                    value.clear();
                    caret = 0;
                    allSelected = false;
                }
                return;
            }

            if (k == juce::KeyPress::leftKey)
            {
                caret = juce::jmax (0, caret - 1);
                allSelected = false;
            }
            else if (k == juce::KeyPress::rightKey)
            {
                caret = juce::jmin (value.length(), caret + 1);
                allSelected = false;
            }
            else if (k == juce::KeyPress::homeKey)
            {
                caret = 0;
                allSelected = false;
            }
            else if (k == juce::KeyPress::endKey)
            {
                caret = value.length();
                allSelected = false;
            }
            else if (k == juce::KeyPress::backspaceKey ||
                     k == juce::KeyPress::deleteKey)
            {
                if (allSelected)
                {
                    value.clear();
                    caret = 0;
                    allSelected = false;
                }
                else if (k == juce::KeyPress::backspaceKey && caret > 0)
                {
                    value = value.substring (0, caret - 1) +
                            value.substring (caret);
                    --caret;
                }
                else if (k == juce::KeyPress::deleteKey)
                    value = value.substring (0, caret) +
                            value.substring (caret + 1);

                error.clear();
            }
            else if (k.getTextCharacter() >= ' ')
                insert (juce::String::charToString (k.getTextCharacter()));
        }

        bool apply (PresetManager& manager, juce::File& target)
        {
            const auto name = values[0].trim();

            if (name.isEmpty() ||
                (name != original.name && name.length() > 16))
            {
                error = "Name must contain 1-16 characters.";
                return false;
            }

            const auto sound = tags();
            const auto author = values[2].trim();

            const auto result = manager.rename (
                original.file, name, &target, &sound, &author);

            if (result.failed())
            {
                error = result.getErrorMessage();
                return false;
            }

            return true;
        }
    };
}