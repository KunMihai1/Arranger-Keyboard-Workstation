#include <JuceHeader.h>
#include "CurrentStyleComponent.h"

namespace TrackInstrumentPlaybackTestValues
{
    const juce::String testName     = "CurrentStyleComponent (a track's chosen instrument is played)";
    const juce::String testCategory = "Unit";

    const juce::String startPlaysChosen   = "Start plays the instrument chosen on the strip, not the file's or the one baked at load";
    const juce::String configTakesStrip   = "a saved arranger configuration plays the strip's instrument and volume";
    const juce::String configKeepsUnset   = "a strip with no instrument keeps the configuration's instrument";
    const juce::String choiceIsReported   = "choosing an instrument on a strip reports its channel and program";
    const juce::String newTrackTakesItsOwn = "picking another track for a strip shows (and reports) that track's instrument, not the old one";
    const juce::String newTrackAsRecorded  = "a picked track with no instrument shows As recorded (and is reported)";
    const juce::String drumPickNotReported = "a picked drum track is not reported (no instrument reload)";
    const juce::String pickedTrackName     = "Bass line";
    const juce::String asRecordedCaption   = "As recorded";
    const juce::String noNoteOn           = "the sequence has no note-on";

    const juce::String styleName = "Style 1";
    constexpr int    trackChannel     = 1;
    constexpr int    filesProgram     = 0;     // Acoustic Grand Piano, in the MIDI file
    constexpr int    programAtLoad    = 24;    // Nylon guitar: the strip's instrument when the style loaded
    constexpr int    chosenProgram    = 40;    // Violin: picked on the strip after the load
    constexpr int    configProgram    = 33;    // Electric Bass in the saved configuration
    constexpr int    noteNumber       = 60;
    constexpr juce::uint8 noteVelocity = 100;
    constexpr double fileTempo        = 120.0;
    constexpr double atStart          = 0.0;
    constexpr double noteOnSeconds    = 0.5;
    constexpr double noteOffSeconds   = 1.0;
    constexpr double configVolume     = 100.0;
    constexpr double stripVolume      = 70.0;
    constexpr int    firstSlot        = 0;
    constexpr int    secondSlot       = 1;
    constexpr int    notReported      = -1;
    constexpr int    noInstrument     = -1;
    constexpr int    notReportedYet   = -2;    // neither a program nor "no instrument"

    // Track playback through the SFZ engine (owner, 2026-12-02: "volume at 0, I still hear everything";
    // a yt2midi song "sounds really wrong": its bends and expression were dropped)
    const juce::String startSendsVolume  = "Start sends each strip's volume to the internal engine, not only to MIDI out";
    const juce::String faderReachesEngine = "a fader move while playing reaches the internal engine (CC7), program too";
    const juce::String drumsNoProgram     = "the drum channel gets its volume but no program change";
    const juce::String expressionPlays    = "the player keeps a file's bends, expression and sustain";
    const juce::String stripOwnsVolume    = "the player drops a file's volume (CC7) and program changes: the strip owns them";
    const juce::String noMetaEvents       = "the player drops meta events (tempo, text)";
    const juce::String volumeNotDelivered = "no CC7 with the strip's volume reached the engine";
    constexpr double mutedVolume       = 0.0;
    constexpr int    channelVolumeCC   = 7;
    constexpr int    expressionCC      = 11;
    constexpr int    sustainCC         = 64;
    constexpr int    expressionValue   = 90;
    constexpr int    sustainDown       = 127;
    constexpr int    fileVolume        = 100;
    constexpr int    bendUp            = 12000;   // of 0-16383, centre 8192
    constexpr int    drumChannel       = 10;
    constexpr int    keepCurrent       = -1;
    constexpr double bendSeconds       = 0.6;
    constexpr double expressionSeconds = 0.7;
    constexpr double tempoMicrosPerQuarter = 500000.0;
    const juce::String lyricText = "la";
    constexpr int    lyricMetaType     = 5;       // Standard MIDI File meta event 0x05: a lyric
    constexpr int    playableCount     = 5;       // note on, note off, bend, CC11, CC64
    const juce::String stopResets      = "Stop puts the tracks' channels back to rest: no bend, pedal up, full expression";
    const juce::String handsKeepExpression = "Stop must not touch a hand's expression (the Effects page owns it)";
    constexpr int    pitchWheelCentre  = 8192;
    constexpr int    sustainUp         = 0;
    constexpr int    expressionFull    = 127;
    constexpr int    handChannel       = 16;      // the right hand
    constexpr int    leftHandChannel   = 1;
    constexpr int    stripChannel      = 2;       // the first style strip's channel
    const juce::String keepCurrentSendsNothing = "keepCurrent for volume and instrument sends nothing";
}

/*
    Owner (2026-11-25): "when selecting an instrument for a track, the change isn't reflected when playing".
    Loading a style bakes a program change into each track's sequence (with the instrument the entry held then) next
    to the MIDI file's own program changes; Start sent the newly chosen program and then the sequence switched it back.
    A saved arranger configuration only took the strips' volumes.
*/
class TrackInstrumentPlaybackTest : public juce::UnitTest
{
public:
    TrackInstrumentPlaybackTest() : juce::UnitTest (TrackInstrumentPlaybackTestValues::testName, TrackInstrumentPlaybackTestValues::testCategory) {}

    void runTest() override
    {
        checkStartPlaysChosenInstrument();
        checkConfigurationTakesStrip();
        checkChoiceIsReported();
        checkNewTrackTakesItsInstrument();
        checkStartSendsStripVolume();
        checkSettingsReachEngine();
        checkPlayableEvents();
    }

private:
    /** The program the channel plays at the sequence's first note-on (the last program change before it). */
    static int programAtFirstNote (const juce::MidiMessageSequence& sequence, int& channelOut)
    {
        int program = TrackInstrumentPlaybackTestValues::notReported;
        std::map<int, int> programPerChannel;
        for (int eventIndex {}; eventIndex < sequence.getNumEvents(); ++eventIndex)
        {
            const auto& message = sequence.getEventPointer (eventIndex)->message;
            if (message.isProgramChange())
                programPerChannel[message.getChannel()] = message.getProgramChangeNumber();
            else if (message.isNoteOn())
            {
                channelOut = message.getChannel();
                const auto found = programPerChannel.find (channelOut);
                return found != programPerChannel.end() ? found->second : program;
            }
        }
        return program;
    }

    void checkStartPlaysChosenInstrument()
    {
        using namespace TrackInstrumentPlaybackTestValues;
        beginTest (startPlaysChosen);

        TrackEntry entry;
        entry.uuid = TrackEntry::generateUUID();
        entry.type = TrackType::Melodic;
        entry.originalBPM = fileTempo;
        entry.instrumentAssociated = programAtLoad;
        entry.originalSequenceTicks.addEvent (juce::MidiMessage::programChange (trackChannel, filesProgram).withTimeStamp (atStart));
        entry.originalSequenceTicks.addEvent (juce::MidiMessage::noteOn (trackChannel, noteNumber, noteVelocity).withTimeStamp (noteOnSeconds));
        entry.originalSequenceTicks.addEvent (juce::MidiMessage::noteOff (trackChannel, noteNumber).withTimeStamp (noteOffSeconds));
        entry.originalSequenceTicks.updateMatchedPairs();

        std::unordered_map<juce::Uuid, TrackEntry*> entries { { entry.uuid, &entry } };
        CurrentStyleComponent panel (styleName, entries, {}, {});
        panel.setMidiInjectCallback ([] (const juce::MidiMessage&) {});   // an output, as the SFZ engine gives
        auto* strip = panel.getAllTracks()[firstSlot];
        strip->setUUID (entry.uuid);
        strip->setInstrumentNumber (programAtLoad);

        panel.applyBPMchangeBeforePlayback (fileTempo, true);   // what loading the style does
        strip->chooseInstrument (chosenProgram);                // the owner picks Violin
        panel.startPlaying();

        int channel = notReported;
        const auto program = programAtFirstNote (entry.sequence, channel);
        expect (channel != notReported, noNoteOn);
        expectEquals (program, chosenProgram);

        panel.stopPlaying (false);
    }

    void checkConfigurationTakesStrip()
    {
        using namespace TrackInstrumentPlaybackTestValues;
        beginTest (configTakesStrip);

        juce::OwnedArray<Track> strips;
        auto* chosen = strips.add (new Track());
        chosen->setUUID (juce::Uuid());
        chosen->setInstrumentNumber (chosenProgram);
        chosen->setVolumeSlider (stripVolume);
        auto* unset = strips.add (new Track());
        unset->setUUID (juce::Uuid());
        unset->setVolumeSlider (stripVolume);

        ArrangerStyle style;
        ArrangerSection section;
        for (auto* strip : strips)
        {
            ArrangerTrack track;
            track.id = strip->getUsedID().toString();
            track.instrument = configProgram;
            track.volume = configVolume;
            section.tracks.push_back (track);
        }
        style.sections.push_back (section);

        CurrentStyleComponent::applyLiveTrackSettings (style, strips);

        const auto& tracks = style.sections.front().tracks;
        expectEquals (tracks[firstSlot].instrument, chosenProgram);
        expectEquals (tracks[firstSlot].volume, stripVolume);

        beginTest (configKeepsUnset);
        expectEquals (tracks[secondSlot].instrument, configProgram);
        expectEquals (tracks[secondSlot].volume, stripVolume);
    }

    void checkChoiceIsReported()
    {
        using namespace TrackInstrumentPlaybackTestValues;
        beginTest (choiceIsReported);

        std::unordered_map<juce::Uuid, TrackEntry*> noEntries;
        CurrentStyleComponent panel (styleName, noEntries, {}, {});
        int reportedChannel = notReported;
        int reportedProgram = notReported;
        panel.onTrackInstrumentChosen = [&] (int channel, int program)
        {
            reportedChannel = channel;
            reportedProgram = program;
        };
        auto* strip = panel.getAllTracks()[secondSlot];
        strip->chooseInstrument (chosenProgram);

        expectEquals (reportedChannel, strip->getChannel());
        expectEquals (reportedProgram, chosenProgram);
    }

    void checkNewTrackTakesItsInstrument()
    {
        using namespace TrackInstrumentPlaybackTestValues;
        beginTest (newTrackTakesItsOwn);

        std::unordered_map<juce::Uuid, TrackEntry*> noEntries;
        CurrentStyleComponent panel (styleName, noEntries, {}, {});
        TrackChosenCallback pickTrack;
        panel.onRequestTrackSelectionFromTrack = [&pickTrack] (TrackChosenCallback onPicked) { pickTrack = std::move (onPicked); };
        int reportedProgram = notReported;
        panel.onTrackInstrumentChosen = [&reportedProgram] (int, int program) { reportedProgram = program; };

        auto* strip = panel.getAllTracks()[secondSlot];
        strip->chooseInstrument (chosenProgram);       // the old track's instrument
        reportedProgram = notReported;
        strip->requestTrackSelection();
        expect (pickTrack != nullptr);
        if (pickTrack != nullptr)
            pickTrack ({ pickedTrackName, juce::Uuid(), TrackTypeNames::melodic, configProgram });
        expectEquals (strip->getInstrumentNumber(), configProgram);
        expectEquals (strip->instrumentCaption(), juce::String (juce::MidiMessage::getGMInstrumentName (configProgram)));
        expectEquals (reportedProgram, configProgram);   // the SFZ engine loads the new channel's instrument

        beginTest (newTrackAsRecorded);
        reportedProgram = notReportedYet;
        strip->requestTrackSelection();
        if (pickTrack != nullptr)
            pickTrack ({ pickedTrackName, juce::Uuid(), TrackTypeNames::melodic, TrackEntryDefaults::notSet });
        expectEquals (strip->getInstrumentNumber(), noInstrument);
        expectEquals (strip->instrumentCaption(), asRecordedCaption);
        expectEquals (reportedProgram, noInstrument);      // reported too: the old instrument's SFZ must not stay loaded

        beginTest (drumPickNotReported);
        reportedProgram = notReportedYet;
        strip->requestTrackSelection();
        if (pickTrack != nullptr)
            pickTrack ({ pickedTrackName, juce::Uuid(), TrackTypeNames::percussion, configProgram });
        expectEquals (reportedProgram, notReportedYet);    // drums play on their own channel: nothing to reload
    }

    /** True when the messages hold a CC with this number and value on this channel. */
    static bool hasController (const std::vector<juce::MidiMessage>& messages, int channel, int number, int value)
    {
        return std::any_of (messages.begin(), messages.end(), [&] (const juce::MidiMessage& message)
        {
            return message.isController() && message.getChannel() == channel
                && message.getControllerNumber() == number && message.getControllerValue() == value;
        });
    }

    void checkStartSendsStripVolume()
    {
        using namespace TrackInstrumentPlaybackTestValues;
        beginTest (startSendsVolume);

        TrackEntry entry;
        entry.uuid = TrackEntry::generateUUID();
        entry.type = TrackType::Melodic;
        entry.originalBPM = fileTempo;
        entry.originalSequenceTicks.addEvent (juce::MidiMessage::noteOn (trackChannel, noteNumber, noteVelocity).withTimeStamp (noteOnSeconds));
        entry.originalSequenceTicks.addEvent (juce::MidiMessage::noteOff (trackChannel, noteNumber).withTimeStamp (noteOffSeconds));
        entry.originalSequenceTicks.updateMatchedPairs();

        std::unordered_map<juce::Uuid, TrackEntry*> entries { { entry.uuid, &entry } };
        CurrentStyleComponent panel (styleName, entries, {}, {});
        std::vector<juce::MidiMessage> engine;   // what the SFZ engine is given (no MIDI out here)
        panel.setMidiInjectCallback ([&engine] (const juce::MidiMessage& message) { engine.push_back (message); });
        auto* strip = panel.getAllTracks()[firstSlot];
        strip->setUUID (entry.uuid);
        strip->setVolumeSlider (mutedVolume);

        panel.applyBPMchangeBeforePlayback (fileTempo, true);
        panel.startPlaying();
        panel.stopPlaying (false);

        expect (hasController (engine, strip->getChannel(), channelVolumeCC, static_cast<int> (mutedVolume)), volumeNotDelivered);
    }

    void checkSettingsReachEngine()
    {
        using namespace TrackInstrumentPlaybackTestValues;
        MultipleTrackPlayer player (std::weak_ptr<juce::MidiOutput> {});
        std::vector<juce::MidiMessage> engine;
        player.onMidiMessage = [&engine] (const juce::MidiMessage& message) { engine.push_back (message); };

        beginTest (faderReachesEngine);
        player.updatePlaybackSettings (trackChannel, static_cast<int> (mutedVolume), chosenProgram);
        expect (hasController (engine, trackChannel, channelVolumeCC, static_cast<int> (mutedVolume)), volumeNotDelivered);
        expect (std::any_of (engine.begin(), engine.end(), [] (const juce::MidiMessage& message)
                { return message.isProgramChange() && message.getProgramChangeNumber() == chosenProgram; }));

        beginTest (drumsNoProgram);
        engine.clear();
        player.updatePlaybackSettings (drumChannel, static_cast<int> (stripVolume), chosenProgram);
        expect (hasController (engine, drumChannel, channelVolumeCC, static_cast<int> (stripVolume)), volumeNotDelivered);
        expect (std::none_of (engine.begin(), engine.end(), [] (const juce::MidiMessage& message) { return message.isProgramChange(); }));

        beginTest (keepCurrentSendsNothing);
        engine.clear();
        player.updatePlaybackSettings (trackChannel, keepCurrent, keepCurrent);
        expect (engine.empty(), keepCurrentSendsNothing);

        beginTest (stopResets);   // a strip's channel (2..15), not a hand's
        TrackEntry entry;
        entry.sequence.addEvent (juce::MidiMessage::noteOn (stripChannel, noteNumber, noteVelocity).withTimeStamp (noteOnSeconds));
        entry.sequence.addEvent (juce::MidiMessage::noteOff (stripChannel, noteNumber).withTimeStamp (noteOffSeconds));
        player.setTracks ({ entry });
        engine.clear();
        player.stop (false);
        expect (std::any_of (engine.begin(), engine.end(), [] (const juce::MidiMessage& message)
                { return message.isPitchWheel() && message.getChannel() == stripChannel && message.getPitchWheelValue() == pitchWheelCentre; }),
                stopResets);
        expect (hasController (engine, stripChannel, sustainCC, sustainUp), stopResets);
        expect (hasController (engine, stripChannel, expressionCC, expressionFull), stopResets);
        for (const int hand : { leftHandChannel, handChannel })
        {
            expect (! hasController (engine, hand, expressionCC, expressionFull), handsKeepExpression);
            expect (! hasController (engine, hand, sustainCC, sustainUp), handsKeepExpression);
        }
    }

    void checkPlayableEvents()
    {
        using namespace TrackInstrumentPlaybackTestValues;
        juce::MidiMessageSequence file;
        file.addEvent (juce::MidiMessage::tempoMetaEvent (static_cast<int> (tempoMicrosPerQuarter)).withTimeStamp (atStart));
        file.addEvent (juce::MidiMessage::textMetaEvent (lyricMetaType, lyricText).withTimeStamp (atStart));
        file.addEvent (juce::MidiMessage::controllerEvent (trackChannel, channelVolumeCC, fileVolume).withTimeStamp (atStart));
        file.addEvent (juce::MidiMessage::programChange (trackChannel, filesProgram).withTimeStamp (atStart));
        file.addEvent (juce::MidiMessage::noteOn (trackChannel, noteNumber, noteVelocity).withTimeStamp (noteOnSeconds));
        file.addEvent (juce::MidiMessage::pitchWheel (trackChannel, bendUp).withTimeStamp (bendSeconds));
        file.addEvent (juce::MidiMessage::controllerEvent (trackChannel, expressionCC, expressionValue).withTimeStamp (expressionSeconds));
        file.addEvent (juce::MidiMessage::controllerEvent (trackChannel, sustainCC, sustainDown).withTimeStamp (expressionSeconds));
        file.addEvent (juce::MidiMessage::noteOff (trackChannel, noteNumber).withTimeStamp (noteOffSeconds));
        file.updateMatchedPairs();

        const auto played = TrackPlayback::playableEvents (file);
        std::vector<juce::MidiMessage> messages;
        for (int eventIndex {}; eventIndex < played.getNumEvents(); ++eventIndex)
            messages.push_back (played.getEventPointer (eventIndex)->message);

        beginTest (expressionPlays);
        expect (std::any_of (messages.begin(), messages.end(), [] (const juce::MidiMessage& message) { return message.isPitchWheel(); }));
        expect (hasController (messages, trackChannel, expressionCC, expressionValue));
        expect (hasController (messages, trackChannel, sustainCC, sustainDown));
        expectEquals (played.getNumEvents(), playableCount);

        beginTest (stripOwnsVolume);
        expect (! hasController (messages, trackChannel, channelVolumeCC, fileVolume));
        expect (std::none_of (messages.begin(), messages.end(), [] (const juce::MidiMessage& message) { return message.isProgramChange(); }));

        beginTest (noMetaEvents);
        expect (std::none_of (messages.begin(), messages.end(), [] (const juce::MidiMessage& message) { return message.isMetaEvent(); }));
    }
};

static TrackInstrumentPlaybackTest trackInstrumentPlaybackTest;
