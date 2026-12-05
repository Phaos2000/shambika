// Shared bank/slot selection for both Shambika themes.
#pragma once
#include "PresetManager.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace ambika_plugin
{
    // The snapshot harness may supply menu results without opening native
    // desktop windows; production always uses the asynchronous JUCE popup.
    inline std::function<int (const juce::PopupMenu&)> testMidiMenuSelection;
    inline void openMidiMenu (juce::PopupMenu& menu, juce::Component* owner,
                             std::function<void (int)> selected)
    {
        if (testMidiMenuSelection) selected (testMidiMenuSelection (menu));
        else menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (owner), std::move (selected));
    }

    inline void showMidiSlotMenu (juce::Component& owner, PresetManager& manager,
                                  PresetInfo info,
                                  std::function<void (const juce::Result&, juce::String)> finished)
    {
        if (info.objectType != StorageObjectType::Program && info.objectType != StorageObjectType::Multi)
            return;
        const auto directory = manager.getDirectory();
        const bool multi = info.objectType == StorageObjectType::Multi;
        juce::Component::SafePointer<juce::Component> safe (&owner);
        auto* library = &manager;
        juce::PopupMenu banks;
        banks.addSectionHeader (multi ? "Select MULTI bank (CC0 26-51)" : "Select PROGRAM bank (CC0 0-25)");
        for (int i = 0; i < 26; ++i)
            banks.addItem (i + 1, juce::String::charToString ((juce::juce_wchar) ('A' + i))
                           + "  (CC0 " + juce::String (i + (multi ? 26 : 0)) + ")");
        openMidiMenu (banks, &owner,
            [safe, library, directory, info, multi, finished] (int choice)
            {
                if (! safe || choice < 1 || choice > 26) return;
                if (library->getDirectory() != directory)
                {
                    finished (juce::Result::fail ("Library folder changed."), {});
                    return;
                }
                const int bank = choice - 1 + (multi ? 26 : 0);
                juce::PopupMenu slots;
                slots.addSectionHeader ("Copy " + info.name);
                for (int group = 0; group < 8; ++group)
                {
                    juce::PopupMenu sub;
                    for (int i = group * 16; i < group * 16 + 16; ++i)
                    {
                        const auto file = library->midiBankFile (bank, i);
                        const auto number = juce::String (i).paddedLeft ('0', 3);
                        juce::String description = "Empty";
                        if (file.exists())
                        {
                            PresetInfo existing;
                            description = PresetManager::readInfo (file, existing)
                                ? existing.name : "Invalid occupied slot";
                        }
                        else if (bank == 0)
                        {
                            description = "ROM fallback";
                            for (const auto& rom : PresetManager::factoryPresets())
                                if (rom.file.getFileName().equalsIgnoreCase (number + ".PRO"))
                                {
                                    description = "ROM: " + rom.name;
                                    break;
                                }
                        }
                        sub.addItem (i + 1, number + "  " + description);
                    }
                    slots.addSubMenu (juce::String (group * 16).paddedLeft ('0', 3)
                                      + "-" + juce::String (group * 16 + 15).paddedLeft ('0', 3), sub);
                }
                openMidiMenu (slots, safe.getComponent(),
                    [safe, library, directory, info, bank, finished] (int selected)
                    {
                        if (! safe || selected < 1 || selected > 128) return;
                        if (library->getDirectory() != directory)
                        {
                            finished (juce::Result::fail ("Library folder changed."), {});
                            return;
                        }
                        const int program = selected - 1;
                        const auto slot = library->midiBankFile (bank, program);
                        const auto label = PresetManager::midiSlotLabel (bank, program);
                        if (slot == info.file || (! slot.exists() && bank != 0))
                        {
                            finished (library->assignMidiSlot (info.file, bank, program), label);
                            return;
                        }
                        // Bank A has ROM fallback even when no user file exists.
                        // Explicitly confirm both ROM overrides and replacement.
                        const bool occupied = slot.exists();
                        juce::MemoryBlock before;
                        if (occupied && ! slot.loadFileAsData (before))
                        {
                            finished (juce::Result::fail ("Cannot read occupied slot."), label);
                            return;
                        }
                        PresetInfo existing;
                        const auto name = occupied && PresetManager::readInfo (slot, existing)
                            ? existing.name : occupied ? juce::String ("Invalid occupied slot") : juce::String ("ROM fallback");
                        juce::PopupMenu confirm;
                        confirm.addSectionHeader (label + " - " + name);
                        confirm.addItem (1, "Cancel");
                        confirm.addItem (2, occupied ? "Replace with " + info.name : "Override ROM with " + info.name);
                        openMidiMenu (confirm, safe.getComponent(),
                            [safe, library, directory, info, bank, program, occupied, before, label, finished] (int answer)
                            {
                                if (! safe || answer != 2) return;
                                juce::MemoryBlock now;
                                const auto file = library->midiBankFile (bank, program);
                                if (library->getDirectory() != directory
                                    || file.exists() != occupied
                                    || (occupied && (! file.loadFileAsData (now) || now != before)))
                                {
                                    finished (juce::Result::fail ("Slot or library changed; select again."), label);
                                    return;
                                }
                                finished (library->assignMidiSlot (info.file, bank, program, occupied), label);
                            });
                    });
            });
    }
}
