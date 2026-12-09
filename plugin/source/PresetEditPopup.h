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
        int anchor = 0;
        int scroll = 0;
        bool selecting = false;

        struct FieldGeometry
        {
            juce::Rectangle<int> area;
            int textX = 0, pitch = 6, columns = 1;
        };
        std::array<FieldGeometry, 3> geometry {};
        juce::String error;

        void begin (const PresetInfo& info)
        {
            original = info;
            values = { info.name,
                       preset_sort::soundTags (info).joinIntoString (", "),
                       info.author };
            error.clear();
            geometry = {};
            focus (0);
        }

        void focus (int index)
        {
            field = index;
            caret = values[(size_t) field].length();
            anchor = caret;
            scroll = 0;
            selecting = false;
        }

        int selectionStart() const { return juce::jmin (anchor, caret); }
        int selectionEnd() const { return juce::jmax (anchor, caret); }
        bool hasSelection() const { return anchor != caret; }
        bool selected (int index, int character) const
        {
            return index == field && character >= selectionStart() && character < selectionEnd();
        }

        // Keep the caret visible without scrolling when it is already on screen.
        int visibleStart (int index, int columns)
        {
            if (index != field) return 0;
            const int length = values[(size_t) field].length();
            columns = juce::jmax (1, columns);
            scroll = juce::jlimit (0, juce::jmax (0, length - columns), scroll);
            if (caret < scroll) scroll = caret;
            if (caret > scroll + columns) scroll = caret - columns;
            return scroll;
        }

        void layoutField (int index, juce::Rectangle<int> area, int textX, int pitch, int columns)
        {
            geometry[(size_t) index] = { area, textX, pitch, columns };
        }

        void moveCaret (int to, bool extend)
        {
            caret = juce::jlimit (0, values[(size_t) field].length(), to);
            if (! extend) anchor = caret;
        }

        int wordBoundary (int position, bool right) const
        {
            const auto& value = values[(size_t) field];
            const auto space = [&] (int i) { return juce::CharacterFunctions::isWhitespace (value[i]); };
            if (right)
            {
                while (position < value.length() && ! space (position)) ++position;
                while (position < value.length() && space (position)) ++position;
            }
            else
            {
                while (position > 0 && space (position - 1)) --position;
                while (position > 0 && ! space (position - 1)) --position;
            }
            return position;
        }

        int characterAt (int index, int x)
        {
            const auto& g = geometry[(size_t) index];
            const int column = juce::jlimit (0, g.columns,
                juce::roundToInt ((float) (x - g.textX) / g.pitch));
            return juce::jmin (values[(size_t) index].length(), visibleStart (index, g.columns) + column);
        }

        bool pointerDown (juce::Point<int> at, bool extend, bool doubleClick)
        {
            selecting = false;
            for (int i = 0; i < 3; ++i)
            {
                if (! geometry[(size_t) i].area.contains (at)) continue;
                const int position = characterAt (i, at.x);
                const bool sameField = field == i;
                if (! sameField) focus (i);
                moveCaret (position, extend && sameField);
                if (doubleClick && ! extend && values[(size_t) field].isNotEmpty())
                {
                    const auto& value = values[(size_t) field];
                    const int character = juce::jmin (position, value.length() - 1);
                    const bool space = juce::CharacterFunctions::isWhitespace (value[character]);
                    int lo = character, hi = character + 1;
                    while (lo > 0 && juce::CharacterFunctions::isWhitespace (value[lo - 1]) == space) --lo;
                    while (hi < value.length() && juce::CharacterFunctions::isWhitespace (value[hi]) == space) ++hi;
                    anchor = lo;
                    caret = hi;
                }
                selecting = true;
                return true;
            }
            return false;
        }

        bool pointerDrag (juce::Point<int> at)
        {
            if (! selecting) return false;
            const auto& g = geometry[(size_t) field];
            const int start = visibleStart (field, g.columns);
            int position = characterAt (field, at.x);
            if (at.x < g.textX) position = start - 1;
            else if (at.x > g.textX + g.pitch * g.columns) position = start + g.columns + 1;
            moveCaret (position, true);
            return true;
        }

        void pointerUp() { selecting = false; }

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
            anchor = caret;
            scroll = 0;
            selecting = false;
            error.clear();
        }

        void eraseSelection()
        {
            if (! hasSelection()) return;
            auto& value = values[(size_t) field];
            const int start = selectionStart(), end = selectionEnd();
            value = value.substring (0, start) + value.substring (end);
            caret = anchor = start;
        }

        void insert (juce::String text)
        {
            auto& value = values[(size_t) field];
            eraseSelection();
            const int limit = field == 0
                ? juce::jmax (16, original.name.length())
                : field == 1 ? 256 : 64;

            text = text.replaceCharacters ("\r\n", "  ");
            text = text.substring (0, juce::jmax (0, limit - value.length()));
            value = value.substring (0, caret) + text + value.substring (caret);
            caret += text.length();
            anchor = caret;
            error.clear();
        }

        void key (const juce::KeyPress& k)
        {
            const auto mods = k.getModifiers();
            const int code = k.getKeyCode();
            const bool shift = mods.isShiftDown();
            const bool command = mods.isCommandDown() || mods.isCtrlDown();
            selecting = false;

            if (code == juce::KeyPress::tabKey)
            {
                focus ((field + (shift ? 2 : 1)) % 3);
                return;
            }

            auto& value = values[(size_t) field];
            if (code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey)
            {
                const bool right = code == juce::KeyPress::rightKey;
                int to = caret;
                if (! shift && ! command && hasSelection())
                    to = right ? selectionEnd() : selectionStart();
                else
                    to = command ? wordBoundary (caret, right) : caret + (right ? 1 : -1);
                moveCaret (to, shift);
                return;
            }
            if (code == juce::KeyPress::homeKey || code == juce::KeyPress::endKey)
            {
                moveCaret (code == juce::KeyPress::homeKey ? 0 : value.length(), shift);
                return;
            }
            if (code == juce::KeyPress::backspaceKey || code == juce::KeyPress::deleteKey)
            {
                if (! hasSelection())
                {
                    const bool right = code == juce::KeyPress::deleteKey;
                    moveCaret (command ? wordBoundary (caret, right) : caret + (right ? 1 : -1), true);
                }
                eraseSelection();
                error.clear();
                return;
            }
            if (command)
            {
                const auto ch = juce::String::charToString (k.getTextCharacter()).toLowerCase();
                if (ch == "a" || code == 'A' || code == 'a')
                {
                    anchor = 0;
                    caret = value.length();
                }
                else if (ch == "v" || code == 'V' || code == 'v')
                    insert (juce::SystemClipboard::getTextFromClipboard());
                else if (ch == "c" || code == 'C' || code == 'c'
                      || ch == "x" || code == 'X' || code == 'x')
                {
                    if (hasSelection())
                    {
                        juce::SystemClipboard::copyTextToClipboard (value.substring (selectionStart(), selectionEnd()));
                        if (ch == "x" || code == 'X' || code == 'x')
                        {
                            eraseSelection();
                            error.clear();
                        }
                    }
                }
                return;
            }

            if (k.getTextCharacter() >= ' ')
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