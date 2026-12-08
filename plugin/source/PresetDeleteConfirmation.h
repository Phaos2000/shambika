#pragma once

// Shared by both editor themes. An ordinary DELETE confirmation never
// authorises permanent removal when the Recycle Bin/Trash operation fails.
#include "PresetManager.h"
#include "AmbikaImport.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace ambika_plugin
{
    using PresetDeleteCompletion = std::function<void (const juce::Result&, bool permanent)>;
#if defined (AMBIKA_TEST_ROOT_MAILBOX)
    // Only ambika_preset_test has this definition; absent from shipped binaries.
    using PermanentDeleteReply = std::function<void (int)>;
    inline std::function<void (const juce::File&, PermanentDeleteReply)> testPermanentDeletePrompt;
#endif

    inline void requestConfirmedPresetDelete (juce::Component& owner, PresetManager& manager,
                                               const juce::File& file, PresetDeleteCompletion completed)
    {
        const juce::Component::SafePointer<juce::Component> safe (&owner);
        bool trashFailed = false;
        const auto result = manager.remove (file, false, &trashFailed);
        completed (result, false);
        if (! trashFailed || safe == nullptr)
            return;

        // Only offer an irreversible retry for the same readable file. Use
        // the existing bounded library-file reader, not just size/time.
        juce::MemoryBlock original;
        const auto modified = file.getLastModificationTime();
        if (ambika_format::readFileCapped (file, original).failed()
            || file.getLastModificationTime() != modified)
        {
            completed (juce::Result::fail ("Could not verify preset for permanent deletion. Nothing was permanently deleted."), false);
            return;
        }

        auto finish = [safe, managerPtr = &manager, file, original = std::move (original),
                       modified, completed = std::move (completed)] (int confirmed)
        {
            if (safe == nullptr)
                return;
            if (confirmed != 1)
            {
                completed (juce::Result::fail ("Permanent deletion cancelled."), false);
                return;
            }
            juce::MemoryBlock now;
            if (ambika_format::readFileCapped (file, now).failed()
                || now != original || file.getLastModificationTime() != modified)
            {
                completed (juce::Result::fail ("Preset changed; permanent deletion cancelled."), false);
                return;
            }
            const auto removal = managerPtr->remove (file, true);
            completed (removal, true);
        };
#if defined (AMBIKA_TEST_ROOT_MAILBOX)
        if (testPermanentDeletePrompt)
        {
            testPermanentDeletePrompt (file, std::move (finish));
            return;
        }
#endif
        // Keep the normal confirmation in each theme. This is a second,
        // separately labelled modal decision after a failed Trash operation.
        auto* alert = new juce::AlertWindow ("Trash unavailable",
            "Permanently delete this preset? This cannot be undone.\n" + file.getFullPathName(),
            juce::MessageBoxIconType::WarningIcon, &owner);
        // Default Enter and Escape cancel; the irreversible action has no
        // automatic keyboard shortcut.
        alert->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey),
                          juce::KeyPress (juce::KeyPress::returnKey));
        alert->addButton ("Delete permanently", 1);
        alert->enterModalState (true, juce::ModalCallbackFunction::create (std::move (finish)), true);
    }
}
