// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

// Development tool: renders every page of the pixel faceplate to PNG at 1x
// and 2x, with a chord playing so the voice LEDs are lit.
//
// Usage: ambika_editor_snapshot <output directory>
// Writes <directory>/<page>-1x.png and <page>-2x.png and prints each path.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <cstdio>

#include "HardwarePanelView.h"
#include "PixelFaceplateView.h"
#include "PluginEditor.h"
#include "PluginParameters.h"
#include "PluginProcessor.h"
#include "parameters.h"

namespace
{
    using Shell = ambika_plugin::AmbikaAudioProcessorEditor;
    using Editor = ambika_plugin::PixelFaceplateView;

    void render (ambika_plugin::AmbikaAudioProcessor& processor, juce::MidiBuffer midi)
    {
        juce::AudioBuffer<float> buffer (2, 512);
        for (int block = 0; block < 10; ++block)
        {
            processor.processBlock (buffer, midi);
            midi.clear();
        }
    }

    void setParameter (ambika_plugin::AmbikaAudioProcessor& processor, const juce::String& id, float value)
    {
        auto* parameter = processor.parameters().getParameter (id);
        if (parameter == nullptr)
        {
            std::printf ("no parameter %s\n", id.toRawUTF8());
            return;
        }
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    }

    // The edited part's voices on the 4P card (EXTRAS > 4P MODES on), the
    // first with another flavour: the FILTER head reads CARD 4P, MIXED
    // flavour when the part has two voices or more. Put back when it ends.
    struct MixedPartCards
    {
        explicit MixedPartCards (ambika_plugin::AmbikaAudioProcessor& p) : processor (p)
        {
            using namespace ambika_plugin;
            keep (kExtrasMasterId);
            keep (additionHostId (AdditionId::FourPoleModes));
            for (int v = 0; v < kNumVoices; ++v)
            {
                keep (voiceCardId (v));
                keep (voiceFlavourId (v));
            }
            setParameter (processor, kExtrasMasterId, 1.0f);
            setParameter (processor, additionHostId (AdditionId::FourPoleModes), 1.0f);
            bool first = true;
            for (int v = 0; v < kNumVoices; ++v)
                if (auto* part = processor.parameters().getParameter (voicePartId (v));
                    part != nullptr && juce::roundToInt (part->convertFrom0to1 (part->getValue())) == processor.editedPart() + 1)
                {
                    setParameter (processor, voiceCardId (v), 1.0f);
                    setParameter (processor, voiceFlavourId (v), first ? 2.0f : 0.0f);
                    first = false;
                }
        }
        ~MixedPartCards()
        {
            for (const auto& [p, value] : kept)
                p->setValueNotifyingHost (value);
        }
        void keep (const juce::String& id)
        {
            if (auto* p = processor.parameters().getParameter (id))
                kept.push_back ({ p, p->getValue() });
        }
        ambika_plugin::AmbikaAudioProcessor& processor;
        std::vector<std::pair<juce::RangedAudioParameter*, float>> kept;
    };

    int failures = 0;

    void writePng (const juce::Image& image, const juce::File& file)
    {
        file.deleteFile();
        juce::FileOutputStream stream (file);
        if (stream.openedOk() && juce::PNGImageFormat().writeImageToStream (image, stream))
            std::printf ("%s\n", file.getFullPathName().toRawUTF8());
        else
        {
            std::printf ("could not write %s\n", file.getFullPathName().toRawUTF8());
            ++failures;
        }
    }

    void snapshot (Editor& editor, const juce::File& dir, const juce::String& name)
    {
        const auto& canvas = editor.renderCanvas();
        writePng (canvas.toImage (2), dir.getChildFile (name + "-1x.png"));
        writePng (canvas.toImage (3), dir.getChildFile (name + "-1h5x.png"));
        writePng (canvas.toImage (4), dir.getChildFile (name + "-2x.png"));
    }
    // A mouse event at a point of the component, for driving its handlers directly.
    juce::MouseEvent mouseAt (juce::Component& c, juce::Point<int> at, juce::Point<int> down, bool dragged)
    {
        const auto now = juce::Time::getCurrentTime();
        return { juce::Desktop::getInstance().getMainMouseSource(), at.toFloat(), juce::ModifierKeys::leftButtonModifier,
                 juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                 juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX,
                 juce::MouseInputSource::defaultTiltY, &c, &c, now, down.toFloat(), now, 1, dragged };
    }

    // The hardware MOD page with the mouse: a drag on an AMOUNT cell moves it, a
    // click on a SOURCE or DESTINATION cell opens its list.
    void hardwareMouse (ambika_plugin::AmbikaAudioProcessor& processor, ambika_plugin::HardwarePanelView& panel,
                        const juce::File& dir)
    {
        const int keptQuarters = panel.sizeQuarters();
        panel.setSizeQuarters (4);
        panel.showPage (1, 0);
        panel.renderImage();
        auto* amount = processor.parameters().getParameter (
            ambika_plugin::partParameterId (processor.editedPart(), juce::String ("mod1_amount")));
        const float before = amount != nullptr ? amount->getValue() : 0.0f;
        const juce::Point<int> cell { 470, 175 };
        panel.mouseDown (mouseAt (panel, cell, cell, false));
        for (int dy = 4; dy <= 40; dy += 4)
            panel.mouseDrag (mouseAt (panel, cell - juce::Point<int> (0, dy), cell, true));
        panel.mouseUp (mouseAt (panel, cell - juce::Point<int> (0, 40), cell, true));
        if (amount == nullptr || amount->getValue() <= before)
        {
            std::printf ("hardware: dragging the slot 1 AMOUNT cell up did not raise it\n");
            ++failures;
        }
        for (const auto& [x, what] : { std::pair { 150, "source" }, { 330, "destination" } })
        {
            panel.showPage (1, 0);
            panel.renderImage();
            const juce::Point<int> at { x, 175 };
            panel.mouseDown (mouseAt (panel, at, at, false));
            panel.mouseUp (mouseAt (panel, at, at, false));
            if (! panel.listOpen())
            {
                std::printf ("hardware: a click on the slot 1 %s cell did not open its list\n", what);
                ++failures;
            }
            panel.openListFor ({});
        }
        // The cursor on the edited part's key: its frame clear of the LEDs.
        const juce::Point<int> key { 34 + 66 * (processor.editedPart() >= 3 ? 1 : 0) + 24, 52 + 30 * (processor.editedPart() % 3) + 8 };
        panel.mouseDown (mouseAt (panel, key, key, false));
        panel.mouseUp (mouseAt (panel, key, key, false));
        for (const int q : { 4, 8 })
        {
            panel.setSizeQuarters (q);
            writePng (panel.renderImage(), dir.getChildFile (juce::String ("part-cursor-") + (q == 4 ? "1x" : "2x") + ".png"));
        }
        panel.setSizeQuarters (keptQuarters);
        if (amount != nullptr)
            amount->setValueNotifyingHost (before);
    }

    // The hardware theme: every page and second page at every size; the
    // window follows the panel size.
    void hardwareSnapshots (ambika_plugin::AmbikaAudioProcessor& processor, Shell& shell, const juce::File& dir)
    {
        using Panel = ambika_plugin::HardwarePanelView;
        dir.createDirectory();
        shell.switchTheme (ambika_plugin::themes::hardware);
        auto* panel = dynamic_cast<Panel*> (shell.view());
        if (panel == nullptr)
        {
            std::printf ("the hardware theme did not install the hardware panel\n");
            ++failures;
            return;
        }
        struct Shot { const char* name; int page, subPage; };
        const Shot shots[] = { { "synth", 0, 0 }, { "mod", 1, 0 }, { "multi", 2, 0 },
                               { "library", 3, 0 }, { "seq", 4, 0 }, { "seq-arp", 4, 1 },
                               { "extras", 5, 0 }, { "options", Panel::kOptionsPage, 0 } };
        const char* sizes[] = { "0h75x", "1x", "1h5x", "2x" };
        for (int si = 0; si < Panel::kNumSizes; ++si)
        {
            const int quarters = Panel::kSizes[si];
            panel->setSizeQuarters (quarters);
            const auto image = panel->renderImage();
            if (shell.getWidth() != Panel::kWidth * quarters / 4 || shell.getHeight() != Panel::kHeight * quarters / 4
                || image.getWidth() != shell.getWidth() || image.getHeight() != shell.getHeight())
            {
                std::printf ("hardware size %d/4 did not resize the editor (%d x %d, image %d x %d)\n", quarters,
                             shell.getWidth(), shell.getHeight(), image.getWidth(), image.getHeight());
                ++failures;
            }
            for (const auto& shot : shots)
            {
                panel->showPage (shot.page, shot.subPage);
                writePng (panel->renderImage(), dir.getChildFile (juce::String (shot.name) + "-" + sizes[si] + ".png"));
            }
            for (const char* list : { "source", "destination" })
            {
                panel->showPage (1, 0);
                panel->openListFor (juce::String ("mod1_") + list);
                writePng (panel->renderImage(), dir.getChildFile (juce::String ("mod-list-") + list + "-" + sizes[si] + ".png"));
            }
            panel->showPage (0, 0);
            panel->openListFor ("osc1_shape");
            writePng (panel->renderImage(), dir.getChildFile (juce::String ("osc-shape-list-") + sizes[si] + ".png"));
            panel->showPage (0, 0);
            panel->openListFor ("lfo1_shape");
            writePng (panel->renderImage(), dir.getChildFile (juce::String ("lfo-shape-list-") + sizes[si] + ".png"));
            // A grouped list opens its categories; Right opens the lit one beside it (M82 / M83).
            for (const char* list : { "source", "destination" })
            {
                panel->showPage (1, 0);
                panel->openListFor (juce::String ("mod1_") + list);
                panel->keyPressed (juce::KeyPress (juce::KeyPress::rightKey));
                writePng (panel->renderImage(), dir.getChildFile (juce::String ("mod-sublist-") + list + "-" + sizes[si] + ".png"));
            }
            panel->openListFor ({});
            // The multi page's short lists: under their cells.
            const std::pair<juce::String, const char*> multiLists[] = {
                { juce::String ("#") + ambika_plugin::kGrooveTemplateId, "groove-list-" },
                { "#" + ambika_plugin::voicePartId (0), "voice-part-list-" },
                { "#" + ambika_plugin::partChannelId (0), "channel-list-" },
                { "#" + ambika_plugin::voicePoleMixId (0), "pole-mix-list-" } };
            for (const auto& [id, name] : multiLists)
            {
                panel->showPage (2, 0);
                panel->renderImage();
                panel->openListFor (id);
                writePng (panel->renderImage(), dir.getChildFile (juce::String (name) + sizes[si] + ".png"));
            }
            panel->openListFor ({});
            {
                // The FILTER head's CARD, POLE MIX and FLAVOUR, the flavour MIXED, and its list.
                const MixedPartCards mixed (processor);
                panel->showPage (0, 0);
                writePng (panel->renderImage(), dir.getChildFile (juce::String ("synth-part-cards-") + sizes[si] + ".png"));
                panel->openPartCardList (ambika_plugin::page_model::kPartFlavour);
                writePng (panel->renderImage(), dir.getChildFile (juce::String ("part-card-list-") + sizes[si] + ".png"));
                panel->openListFor ({});
            }
            panel->showPage (0, 0);
            panel->openSave();
            writePng (panel->renderImage(), dir.getChildFile (juce::String ("save-") + sizes[si] + ".png"));
            panel->showPage (0, 0);
            panel->setView (true);
            writePng (panel->renderImage(), dir.getChildFile (juce::String ("view-") + sizes[si] + ".png"));
            panel->setView (false);
            panel->showPage (0, 0);
        }

        hardwareMouse (processor, *panel, dir);

        // Screen readers: one titled child per control, sliders for the knobs.
        panel->showPage (0, 0);
        panel->renderImage();
        int untitled = 0;
        for (auto* child : panel->getChildren())
            untitled += child->getTitle().isEmpty() ? 1 : 0;
        const int sliders = panel->countAccessible (juce::AccessibilityRole::slider);
        const int buttons = panel->countAccessible (juce::AccessibilityRole::button);
        if (panel->getNumChildComponents() == 0 || untitled > 0 || sliders == 0 || buttons == 0)
        {
            std::printf ("hardware accessibility: %d children, %d untitled, %d sliders, %d buttons\n",
                         panel->getNumChildComponents(), untitled, sliders, buttons);
            ++failures;
        }
        // A second press of EXTRAS returns to the page it was pressed on.
        panel->showPage (4, 0);
        panel->selectPage (ambika_plugin::page_model::kExtras);
        const int inExtras = panel->currentPage();
        panel->selectPage (ambika_plugin::page_model::kExtras);
        if (inExtras != ambika_plugin::page_model::kExtras || panel->currentPage() != 4)
        {
            std::printf ("hardware: EXTRAS does not toggle back (%d, %d)\n", inExtras, panel->currentPage());
            ++failures;
        }
        // EXTRAS off: an added control is locked, and the added values (the
        // YAM shapes) are out of reach, as on the pixel theme.
        {
            using ambika_plugin::AdditionId;
            auto* shape = processor.parameters().getParameter (ambika_plugin::partParameterId (processor.editedPart(), juce::String ("osc1_shape")));
            processor.setExtra (AdditionId::Unison, false);
            processor.setExtra (AdditionId::Yam, false);
            if (shape != nullptr)
                shape->setValueNotifyingHost (shape->getDefaultValue());
            panel->showPage (2, 0);
            panel->renderImage();
            const bool unisonLocked = ! panel->setAccessibleValue ("voices unison", 1.0);
            panel->showPage (0, 0);
            panel->renderImage();
            const bool shapeSet = panel->setAccessibleValue ("osc 1 shape", 1.0);
            const int shapeIndex = shape != nullptr ? juce::roundToInt (shape->convertFrom0to1 (shape->getValue())) : -1;
            processor.setExtra (AdditionId::Unison, true);
            processor.setExtra (AdditionId::Yam, true);
            panel->showPage (2, 0);
            panel->renderImage();
            const bool unisonFree = panel->setAccessibleValue ("voices unison", 0.0);
            if (! unisonLocked || ! unisonFree || ! shapeSet || shapeIndex != ambika::WAVEFORM_LAST - 1)
            {
                std::printf ("hardware EXTRAS greying: unison locked %d, free %d, shape set %d, shape %d (want %d)\n",
                             unisonLocked, unisonFree, shapeSet, shapeIndex, (int) ambika::WAVEFORM_LAST - 1);
                ++failures;
            }
            if (shape != nullptr)
                shape->setValueNotifyingHost (shape->getDefaultValue());
        }
        panel->showPage (0, 0);
        if (processor.hardwareZoomQuarters() != 8)
        {
            std::printf ("the hardware size is not kept\n");
            ++failures;
        }
        // Fit to a 1024 x 728 screen: the boxed panel fits at 1x (1008 x 648), the
        // saved size stays 2x, and OPTIONS greys the sizes that do not fit.
        const auto shellFits = panel->sizeFits;
        panel->sizeFits = [] (juce::Point<int> s)
        {
            return s.x + Shell::kFrameWidth <= 1024 && s.y + Shell::kFrameHeight <= 728;
        };
        panel->fitToScreen();
        if (panel->sizeQuarters() != 4 || processor.hardwareZoomQuarters() != 8 || shell.getWidth() != 1008
            || shell.getHeight() != 648)
        {
            std::printf ("hardware fit to 1024 x 728: size %d/4, saved %d/4, window %d x %d (want 4, 8, 1008 x 648)\n",
                         panel->sizeQuarters(), processor.hardwareZoomQuarters(), shell.getWidth(), shell.getHeight());
            ++failures;
        }
        panel->showPage (Panel::kOptionsPage, 0);
        writePng (panel->renderImage(), dir.getChildFile ("options-fitted-0h75x.png"));
        panel->sizeFits = shellFits;
        panel->showPage (0, 0);
        panel->setSizeQuarters (4);
        shell.switchTheme (ambika_plugin::themes::pixel);
    }
}

int main (int argc, char** argv)
{
    Shell::checkScreen = false;  // sizes in this test do not depend on the screen it runs on
    ambika_plugin::testNoCursorWarp = true;  // the drags here never move the real cursor
    ambika_plugin::testNoFileChooser = true;  // PRESET FOLDER > CHOOSE never opens a file chooser
    if (argc < 2)
    {
        std::printf ("usage: %s <output directory>\n", argv[0]);
        return 2;
    }
    juce::ScopedJuceInitialiser_GUI juceInit;
    const juce::File dir { juce::String (argv[1]) };
    dir.createDirectory();

    // Never touch the user's real settings (the zoom is remembered there).
    const auto settingsFile = juce::File::createTempFile ("eureka-snapshot.settings");
    ambika_plugin::AmbikaAudioProcessor::userSettingsFile() = settingsFile;
    ambika_plugin::PresetManager::documentsFolder() = juce::File::createTempFile ("shambika-snapshot-docs");

    ambika_plugin::AmbikaAudioProcessor processor;
    // Never touch the user's real preset folder.
    const auto presetDir = juce::File::createTempFile ("eureka-snapshot-presets");
    presetDir.createDirectory();
    processor.presets().setDirectory (presetDir);
    processor.setPlayConfigDetails (0, 2, 48000.0, 512);
    processor.prepareToPlay (48000.0, 512);

    juce::MidiBuffer chord;
    for (int note : { 48, 55, 60, 64 })
        chord.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
    render (processor, chord);

    std::unique_ptr<Shell> shell (dynamic_cast<Shell*> (processor.createEditor()));
    if (shell != nullptr)
        shell->switchTheme (ambika_plugin::themes::pixel);
    auto* editor = shell != nullptr ? dynamic_cast<Editor*> (shell->view()) : nullptr;
    if (editor == nullptr)
    {
        std::printf ("the editor is not the pixel faceplate\n");
        return 1;
    }
    if (shell->getWidth() != editor->preferredSize().x || shell->getHeight() != editor->preferredSize().y)
    {
        std::printf ("editor size %d x %d does not match the zoom\n", shell->getWidth(), shell->getHeight());
        ++failures;
    }

    // A second press of EXTRAS returns to the page it was pressed on.
    {
        editor->showPage (4);
        editor->toggleExtras();
        const int inExtras = editor->currentPage();
        editor->toggleExtras();
        const int afterKey = editor->currentPage();
        if (inExtras != ambika_plugin::page_model::kExtras || afterKey != 4)
        {
            std::printf ("pixel: EXTRAS does not toggle back (%d, %d)\n", inExtras, afterKey);
            ++failures;
        }
        editor->showPage (0);
    }

    // Synth page: default focus, then the detailed line after an edit, then
    // each scope.
    editor->showPage (0);
    snapshot (*editor, dir, "synth");
    editor->focusParameter ("filter_cutoff", true);
    snapshot (*editor, dir, "synth-filter-edit");
    editor->focusParameter ("env1_attack");
    snapshot (*editor, dir, "synth-envelope");
    editor->focusParameter ("lfo2_shape");
    snapshot (*editor, dir, "synth-lfo");
    editor->focusParameter ("mix_balance");
    snapshot (*editor, dir, "synth-mixer");

    // Modulation matrix, both pages; slot 14 is the mod-wheel slot.
    setParameter (processor, "mod1_amount", 40.0f);
    setParameter (processor, "mod2_amount", -25.0f);
    setParameter (processor, "mod10_amount", 63.0f);
    editor->showPage (1);
    snapshot (*editor, dir, "mod-1-8");
    editor->selectSlot (13);
    snapshot (*editor, dir, "mod-9-16");
    // Each cascading list: its first level, then one group opened beside it.
    editor->showList ("mod14_source");
    snapshot (*editor, dir, "mod-list-source");
    editor->showListCategory (1);
    snapshot (*editor, dir, "mod-list-source-group");
    editor->showList ("mod14_destination");
    snapshot (*editor, dir, "mod-list-destination");
    editor->showListCategory (2);
    snapshot (*editor, dir, "mod-list-destination-group");
    editor->showPage (0);
    editor->showList ("osc1_shape");
    snapshot (*editor, dir, "osc-shape-list");
    editor->showListCategory (1);
    snapshot (*editor, dir, "osc-shape-list-group");
    editor->showList ("lfo1_shape");
    snapshot (*editor, dir, "lfo-shape-list");
    editor->showListCategory (1);
    snapshot (*editor, dir, "lfo-shape-list-group");
    editor->showPage (0);
    if (auto* card = processor.parameters().getParameter (ambika_plugin::voiceCardId (0)))
    {
        // Voice 1 on an SMR4 card: its settings list (the jumper).
        const float keptCard = card->getValue();
        card->setValueNotifyingHost (card->convertTo0to1 (2.0f));
        editor->showPage (2);
        editor->showCardSettings (0);
        snapshot (*editor, dir, "card-settings-list");
        card->setValueNotifyingHost (keptCard);
    }
    {
        // The FILTER head's CARD, POLE MIX and FLAVOUR, the flavour MIXED, and its list.
        const MixedPartCards mixed (processor);
        editor->showPage (0);
        snapshot (*editor, dir, "synth-part-cards");
        editor->showPartCards (ambika_plugin::page_model::kPartFlavour);
        snapshot (*editor, dir, "part-card-list");
    }
    editor->showPage (1);
    editor->focusParameter ("modifier2_operator");
    snapshot (*editor, dir, "mod-modifier");

    // Seq page: an arpeggio running, a sequence ramp, a pattern with rests,
    // a tie and varied velocities.
    setParameter (processor, "arp_mode", 1.0f);
    setParameter (processor, "arp_pattern", 5.0f);
    for (int i = 1; i <= 16; ++i)
    {
        const juce::String n (i);
        setParameter (processor, "seq1_step" + n, (float) (i * 15));
        setParameter (processor, "seq2_step" + n, (float) ((i * 97) % 256));
        setParameter (processor, "pattern_note" + n, (float) (48 + (i * 5) % 24));
        setParameter (processor, "pattern_velocity" + n, (float) (40 + (i * 23) % 88));
        setParameter (processor, "pattern_gate" + n, i % 5 == 0 ? 0.0f : 1.0f);
        setParameter (processor, "pattern_legato" + n, i == 3 || i == 12 ? 1.0f : 0.0f);
    }
    setParameter (processor, "seq2_steps", 12.0f);
    juce::MidiBuffer arpChord;
    for (int note : { 48, 52, 55 })
        arpChord.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
    render (processor, arpChord);
    editor->showPage (4);
    snapshot (*editor, dir, "seq");
    editor->focusParameter ("pattern_note3", true);
    snapshot (*editor, dir, "seq-pattern-edit");
    setParameter (processor, "arp_mode", 0.0f);

    editor->showPage (2);
    snapshot (*editor, dir, "multi");

    // Two parts: voices 1-3 on part 1, 4-6 on part 2, a different patch on
    // part 2, part 2 from C3 up.
    for (int v = 0; v < 6; ++v)
        setParameter (processor, ambika_plugin::voicePartId (v), v < 3 ? 1.0f : 2.0f);
    setParameter (processor, ambika_plugin::kVoiceModeId, 1.0f);  // cyclic
    setParameter (processor, ambika_plugin::kUnisonId, 2.0f);
    setParameter (processor, "p2_osc1_waveform", 21.0f);
    setParameter (processor, "p2_filter_mode", 1.0f);
    setParameter (processor, "p2_filter_resonance", 50.0f);
    setParameter (processor, "p2_env1_attack", 60.0f);
    setParameter (processor, ambika_plugin::partKeyLowId (1), 60.0f);
    juce::MidiBuffer twoParts;
    twoParts.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100), 0);
    twoParts.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
    render (processor, twoParts);
    snapshot (*editor, dir, "multi-2parts");

    // Filter cards: voice 2 a 4P in a 4-Pole Mission mode (additions), voice
    // 3 an SMR4, voice 6 an SMR4 with the 2-pole jumper. Then the 4P mode of
    // voice 2 while it is being turned.
    setParameter (processor, ambika_plugin::voiceCardId (1), 1.0f);
    setParameter (processor, ambika_plugin::voicePoleMixId (1), 9.0f);
    setParameter (processor, ambika_plugin::voiceFlavourId (1), 2.0f);
    setParameter (processor, ambika_plugin::voiceCardId (2), 2.0f);
    setParameter (processor, ambika_plugin::voiceCardId (5), 3.0f);
    editor->showPage (2);
    snapshot (*editor, dir, "multi-cards");
    editor->focusParameter (ambika_plugin::voicePoleMixId (1), true);
    snapshot (*editor, dir, "multi-cards-edit");
    for (int v = 0; v < 6; ++v)
        setParameter (processor, ambika_plugin::voiceCardId (v), 0.0f);
    setParameter (processor, ambika_plugin::voicePoleMixId (1), 0.0f);
    setParameter (processor, ambika_plugin::voiceFlavourId (1), 0.0f);

    editor->editPart (1);
    editor->showPage (0);
    editor->focusParameter ("osc1_shape");
    snapshot (*editor, dir, "synth-part2");

    // Part 2 with a resonant low-pass on the filter graph.
    setParameter (processor, "p2_filter_mode", 0.0f);
    setParameter (processor, "p2_filter_cutoff", 60.0f);
    setParameter (processor, "p2_filter_resonance", 45.0f);
    editor->focusParameter ("filter_cutoff");
    snapshot (*editor, dir, "synth-filter");

    // Presets: a few saved sounds.
    auto& presets = processor.presets();
    presets.save (0, "Warm Saw Keys", { "Keys", "Poly" }, "eureka", "Default-ish saw, slow filter.", true);
    presets.save (1, "Vox Choir", { "Vocal", "Pad" }, "eureka", "Male formant wavetable through the BP filter.", true);
    presets.save (2, "Acid Line", { "Bass", "Mono", "acid" }, "someone", {}, true);
    presets.save (3, "Glass Bell", { "Bell", "FX" }, {}, {}, true);
    presets.saveMulti ("Split Setup", { "Keys" }, "eureka", "Keys below C3, choir above.", true);
    setParameter (processor, "p2_filter_resonance", 30.0f);
    editor->showPage (3);
    snapshot (*editor, dir, "presets");

    // The section header looks, on the synth page.
    editor->showPage (0);
    editor->focusParameter ("osc1_shape");
    for (int style = 0; style < 10; ++style)
    {
        editor->setHeaderStyle (style);
        snapshot (*editor, dir, "header-style-" + juce::String (style));
    }

    // Comparison sheet of the header options, written beside the snapshot
    // directory. The purple row recolours the navy ink, so it is a mock-up
    // outside the 16-colour palette.
    {
        struct Option { int style; const char* label; bool purple; };
        static const Option options[] = {
            { 2, "1  Navy, white text (current)", false },
            { 3, "2  Wood brown, gold text", false },
            { 4, "3  Dark teal, bright teal text", false },
            { 5, "4  Dark red, white text", false },
            { 6, "5  Silver, black text", false },
            { 7, "6  Silver, dark red text", false },
            { 8, "7  Silkscreen: plain band, white text, red rule", false },
            { 2, "8  Royal purple, white text (would replace navy in the palette)", true },
            { 9, "9  Bright red, white text", false } };
        const int count = (int) std::size (options);
        const int cropY = 132, cropH = 220, labelH = 24, w = Editor::canvasWidth * 2;
        juce::Image sheet (juce::Image::ARGB, w, count * (cropH + labelH), true, juce::SoftwareImageType());
        {
            juce::Graphics g (sheet);
            g.fillAll (juce::Colours::black);
            g.setFont (16.0f);
            for (int i = 0; i < count; ++i)
            {
                editor->setHeaderStyle (options[i].style);
                auto image = editor->renderCanvas().toImage (4);
                if (options[i].purple)
                    for (int y = cropY; y < cropY + cropH; ++y)
                        for (int x = 0; x < w; ++x)
                            if (image.getPixelAt (x, y) == juce::Colour (0xff000080))
                                image.setPixelAt (x, y, juce::Colour (0xff4a1090));
                const int top = i * (cropH + labelH);
                g.setColour (juce::Colours::white);
                g.drawText (options[i].label, 8, top, w - 16, labelH, juce::Justification::centredLeft);
                g.drawImage (image, 0, top + labelH, w, cropH, 0, cropY, w, cropH);
            }
        }
        const auto optionsDir = dir.getSiblingFile ("header-options");
        optionsDir.createDirectory();
        writePng (sheet, optionsDir.getChildFile ("sheet.png"));
    }

    // Full-page mock-ups of the red and silver looks. Each shows the page with
    // the logo on a panel in the header colour and, under it, the top strip
    // with the other logo treatment (letters in the header colour on black).
    {
        struct Mock { int style; const char* file; const char* label; const char* other; };
        static const Mock mocks[] = {
            { 5, "mock-dark-red.png", "Dark red headers, white text.  Logo A: white letters on a dark red panel", "Logo B: red letters on black" },
            { 9, "mock-bright-red.png", "Bright red headers, white text.  Logo A: white letters on a red panel", "Logo B: red letters on black" },
            { 6, "mock-silver.png", "Silver headers, black text.  Logo A: black letters on a silver panel", "Logo B: silver letters on black (the logo as it is now)" } };
        const int w = Editor::canvasWidth * 2, pageH = Editor::canvasHeight * 2, stripH = 232, labelH = 24;
        const auto optionsDir = dir.getSiblingFile ("header-options");
        for (const auto& mock : mocks)
        {
            juce::Image out (juce::Image::ARGB, w, labelH + pageH + labelH + stripH, true, juce::SoftwareImageType());
            {
                juce::Graphics g (out);
                g.fillAll (juce::Colours::black);
                g.setFont (16.0f);
                g.setColour (juce::Colours::white);
                editor->setHeaderStyle (mock.style);
                editor->setLogoVariant (0);
                g.drawText (mock.label, 8, 0, w - 16, labelH, juce::Justification::centredLeft);
                g.drawImageAt (editor->renderCanvas().toImage (4), 0, labelH);
                editor->setLogoVariant (1);
                g.drawText (mock.other, 8, labelH + pageH, w - 16, labelH, juce::Justification::centredLeft);
                g.drawImage (editor->renderCanvas().toImage (4), 0, labelH + pageH + labelH, w, stripH, 0, 0, w, stripH);
            }
            writePng (out, optionsDir.getChildFile (mock.file));
        }
        {
            juce::Image out (juce::Image::ARGB, w, labelH + pageH + labelH + stripH, true, juce::SoftwareImageType());
            juce::Graphics g (out);
            g.fillAll (juce::Colours::black);
            g.setFont (16.0f);
            g.setColour (juce::Colours::white);
            editor->setHeaderStyle (5);
            editor->setLogoVariant (3);
            g.drawText ("Dark red headers.  Logo D: silver letters on black (default)", 8, 0, w - 16, labelH, juce::Justification::centredLeft);
            g.drawImageAt (editor->renderCanvas().toImage (4), 0, labelH);
            editor->setLogoVariant (2);
            g.drawText ("Logo C: white letters on black", 8, labelH + pageH, w - 16, labelH, juce::Justification::centredLeft);
            g.drawImage (editor->renderCanvas().toImage (4), 0, labelH + pageH + labelH, w, stripH, 0, 0, w, stripH);
            writePng (out, optionsDir.getChildFile ("mock-logo-silver.png"));
        }
        editor->setLogoVariant (3);
    }
    editor->setHeaderStyle (5);

    // Character display size options, as one labelled comparison sheet of the top bar.
    {
        namespace px = ambika_plugin::pixel;
        editor->showPage (0);
        const auto& live = editor->renderCanvas();
        px::Canvas plate (Editor::canvasWidth, Editor::canvasHeight);
        plate.plate();
        constexpr int stripH = 108, labelH = 14;
        const juce::String d = juce::String::charToString (px::kDelimiter);
        const juce::String readout = "shap  saw" + d + "parm    0" + d + "rang    0" + d + "tune    0";
        const juce::String message = "saved: warm analog brass ensemble";
        const juce::String name = "p2 warm analog brass ensemble*", tags = "brass, pad, poly, vintage, ensemble";

        auto strip = [&] (const juce::String& label, int option)
        {
            px::Canvas c (Editor::canvasWidth, labelH + stripH);
            for (int y = 0; y < stripH; ++y)
                for (int x = 0; x < Editor::canvasWidth; ++x)
                    c.put (x, labelH + y, live.at (x, y));
            c.fill (0, 0, Editor::canvasWidth, labelH, px::BLK);
            c.text7 (label, 6, 4, px::WH);
            auto restore = [&] (int x0, int y0, int w, int h)
            {
                for (int y = y0; y < y0 + h; ++y)
                    for (int x = x0; x < x0 + w; ++x)
                        c.put (x, labelH + y, plate.at (x, y));
            };
            const int o = labelH;
            if (option == 0)  // B: as built now
            {
                c.fill (131, o + 21, 239, 16, px::BLK);
                c.vfd (131, o + 21, readout, message, 40);
                c.fill (395, o + 21, 227, 16, px::BLK);
                c.vfd (395, o + 21, name, tags, 38);
            }
            else
            {
                restore (118, 4, 522, 50);
                c.well (122, o + 8, 508, 42);
                c.fill (126, o + 12, 500, 34, px::BLK);
                c.vfd (137, o + 13, readout, message, 40, 2);
                if (option == 1)  // A: small logo, narrow program window under it
                {
                    restore (0, 4, 118, 50);
                    c.well (10, o + 8, 106, 16);
                    c.fill (12, o + 10, 102, 12, px::BLK);
                    c.logo (40, o + 10, 1, 0);
                    c.well (10, o + 26, 106, 24);
                    c.fill (12, o + 28, 102, 20, px::BLK);
                    c.vfd (15, o + 30, name.substring (0, 16), tags.substring (0, 16), 16);
                }
                else  // C: no program window; the name goes in the PROGRAM caption
                {
                    auto caption = name.toUpperCase();
                    while (px::Canvas::width7 (caption) > 146)
                        caption = caption.dropLastCharacters (1);
                    c.headerBand (326, o + 92, 154, px::Canvas::width7 (caption) + 4, 5);
                    c.text7 (caption, 330, o + 94, px::WH);
                }
            }
            return c.toImage (4);
        };

        std::vector<juce::Image> strips;
        const auto before = juce::ImageFileFormat::loadFrom (dir.getSiblingFile ("before").getChildFile ("synth-2x.png"));
        if (before.isValid())
        {
            px::Canvas label (Editor::canvasWidth, labelH);
            label.fill (0, 0, Editor::canvasWidth, labelH, px::BLK);
            label.text7 ("BEFORE: LAST COMMIT (SMALLER KNOBS AND LETTERING)", 6, 4, px::WH);
            juce::Image img (juce::Image::RGB, 1280, (labelH + stripH) * 2, true);
            juce::Graphics g (img);
            g.drawImageAt (label.toImage (4), 0, 0);
            g.drawImage (before, 0, labelH * 2, 1280, stripH * 2, 0, 0, 1280, stripH * 2);
            strips.push_back (img);
        }
        strips.push_back (strip ("B: KEEP THE DISPLAY TEXT SIZE (BUILT NOW)", 0));
        strips.push_back (strip ("A: DOUBLE THE DISPLAY - SMALL LOGO, 16-COLUMN PROGRAM WINDOW UNDER IT", 1));
        strips.push_back (strip ("C: DOUBLE THE DISPLAY - NO PROGRAM WINDOW, NAME IN THE PROGRAM CAPTION", 2));
        int h = 0;
        for (auto& s : strips)
            h += s.getHeight() + 8;
        juce::Image sheet (juce::Image::RGB, 1280, h, true);
        {
            juce::Graphics g (sheet);
            g.fillAll (juce::Colours::black);
            int y = 0;
            for (auto& s : strips)
            {
                g.drawImageAt (s, 0, y);
                y += s.getHeight() + 8;
            }
        }
        const auto displayDir = dir.getParentDirectory().getSiblingFile ("display-options");
        displayDir.createDirectory();
        writePng (sheet, displayDir.getChildFile ("sheet.png"));
    }

    // YAM oscillators: yam_csaw (notch) on osc 1, yam_square with PWM on osc 2.
    setParameter (processor, "p2_osc1_waveform", 43.0f);  // yam_csaw
    setParameter (processor, "p2_osc1_parameter", 70.0f);
    setParameter (processor, "p2_osc2_waveform", 38.0f);  // yam_square
    setParameter (processor, "p2_osc2_parameter", 60.0f);
    snapshot (*editor, dir, "synth-yam");
    editor->showPage (0);
    editor->showSaveDialog();
    snapshot (*editor, dir, "save-dialog");
    editor->showSaveMultiDialog();
    snapshot (*editor, dir, "save-multi-dialog");
    editor->showOptions();
    snapshot (*editor, dir, "options");

    // The EXTRAS page: all on, a mix with PAN MOD in focus, and the hardware.
    editor->hideOptions();
    editor->showPage (5);
    snapshot (*editor, dir, "extras");
    processor.setExtra (ambika_plugin::AdditionId::Unison, false);
    processor.setExtra (ambika_plugin::AdditionId::Yam, false);
    editor->focusParameter (ambika_plugin::additionHostId (ambika_plugin::AdditionId::PanMod));
    snapshot (*editor, dir, "extras-mixed");
    processor.setExtrasMaster (false);
    editor->showPage (5);
    snapshot (*editor, dir, "extras-hardware");
    editor->showPage (2);
    snapshot (*editor, dir, "multi-hardware");
    processor.setAllExtras (true);
    processor.setExtra (ambika_plugin::AdditionId::TunedWhistle, false);
    editor->showPage (0);

    // Colours popup, in its own folder: the wheel and swatches are outside
    // the 16 inks. Default colours, then a chosen pair with seeded palettes.
    {
        const auto coloursDir = dir.getSiblingFile ("colours-popup");
        coloursDir.createDirectory();
        const auto both = [&] (const juce::String& name)
        {
            writePng (editor->paintedImage (2), coloursDir.getChildFile (name + "-1x.png"));
            writePng (editor->paintedImage (4), coloursDir.getChildFile (name + "-2x.png"));
        };
        editor->setColours (0, 0);
        editor->showColours (20261128);
        both ("colours-default");
        editor->setColours (0x40c8f0, 0xf05030);
        both ("colours-custom");
        if ((editor->currentPalette().argb (ambika_plugin::pixel::VON) & 0xffffffu) != 0x40c8f0u || (editor->currentPalette().argb (ambika_plugin::pixel::LED_ON) & 0xffffffu) != 0xf05030u
            || editor->currentPalette().argb (ambika_plugin::pixel::GOLD) != ambika_plugin::pixel::defaultArgb (ambika_plugin::pixel::GOLD))
        {
            std::printf ("the chosen colours did not tint the display and LED inks only\n");
            ++failures;
        }
        processor.setAllExtras (false);
        editor->paintedImage (2);
        if ((editor->currentPalette().argb (ambika_plugin::pixel::VON) & 0xffffffu) != 0x40c8f0u)
        {
            std::printf ("EXTRAS off changed the chosen colours (the colours are not an EXTRA)\n");
            ++failures;
        }
        processor.setAllExtras (true);
        editor->setColours (0, 0);
        editor->showOptions();
        editor->renderCanvas();
    }

    // Zoom: the window follows, and the setting is kept in the plug-in state.
    editor->setZoom (6);
    if (shell->getWidth() != Editor::canvasWidth * 3 || processor.editorZoomHalves() != 6)
    {
        std::printf ("zoom 3x did not resize the editor\n");
        ++failures;
    }
    editor->setZoom (3);
    if (shell->getWidth() != 960 || shell->getHeight() != 600 || processor.editorZoomHalves() != 3)
    {
        std::printf ("zoom 1.5x did not resize the editor\n");
        ++failures;
    }

    // The last size picked is remembered for new instances, and a song cannot change it.
    {
        ambika_plugin::AmbikaAudioProcessor second;
        juce::MemoryBlock song;
        processor.getStateInformation (song);
        second.setEditorZoomHalves (6);
        second.setStateInformation (song.getData(), (int) song.getSize());
        if (second.editorZoomHalves() != 6)
        {
            std::printf ("loading a song changed the zoom\n");
            ++failures;
        }
        second.setEditorZoomHalves (3);
    }
    {
        ambika_plugin::AmbikaAudioProcessor third;
        if (third.editorZoomHalves() != 3)
        {
            std::printf ("a new instance did not open at the last zoom (got %d)\n", third.editorZoomHalves());
            ++failures;
        }
    }
    editor->setZoom (4);

    hardwareSnapshots (processor, *shell, dir.getSiblingFile ("hardware"));

    presetDir.deleteRecursively();
    settingsFile.deleteFile();
    processor.editorBeingDeleted (shell.get());
    shell.reset();
    return failures == 0 ? 0 : 1;
}
