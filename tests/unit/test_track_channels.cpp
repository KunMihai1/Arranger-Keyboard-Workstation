#include <JuceHeader.h>
#include "CurrentStyleComponent.h"
#include "PersistedKeys.h"

namespace TrackChannelsTestValues
{
    const juce::String testName     = "CurrentStyleComponent (each track plays on its strip's channel)";
    const juce::String testCategory = "Unit";

    const juce::String classicAfterEmpty   = "classic play: a track after an empty strip plays on its strip's channel";
    const juce::String arrangerAfterEmpty  = "arranger: a track after an empty strip gets its instrument on its strip's channel";
    const juce::String configMovesToStrip  = "a saved configuration's track and its notes move to the strip's channel";
    const juce::String removedKeepsOthers  = "removing a track does not take over another strip's channel";
    const juce::String melodicLeavesDrums  = "a melodic track picked into the drum strip leaves the drum channel";
    const juce::String noNoteOn            = "the player sent no note-on for the track";
    const juce::String noProgramChange     = "the arranger sent no program change for the track";

    const juce::String styleName  = "Channels";
    const juce::String styleId    = "channels-style";
    const juce::String pianoName  = "Piano";
    const juce::String bassName   = "Bass";
    const juce::String drumsName  = "Drums";

    constexpr int    fileChannel     = 1;
    constexpr int    pianoProgram    = 0;     // Acoustic Grand Piano
    constexpr int    bassProgram     = 33;    // Electric Bass (finger)
    constexpr int    pianoNote       = 60;
    constexpr int    bassNote        = 40;
    constexpr int    drumNote        = 36;
    constexpr juce::uint8 noteVelocity = 100;
    constexpr double styleTempo      = 120.0;
    constexpr double noteOnSeconds   = 0.5;
    constexpr double noteOffSeconds  = 1.0;
    constexpr double stripVolume     = 100.0;
    constexpr int    noInstrument    = -1;
    constexpr int    notFound        = -1;
    constexpr int    firstSlot       = 0;
    constexpr int    secondSlot      = 1;
    constexpr int    thirdSlot       = 2;
    constexpr int    drumChannel     = 10;
    constexpr int    configChannel   = 2;     // where the configuration was saved
    constexpr int    stripChannel    = 5;     // where the strip plays now
    constexpr double atBeatZero      = 0.0;
    constexpr juce::uint32 noteWaitMs = 3000;  // the note is at 0.5 s
    constexpr int    pollMs          = 10;
}

/*
    Owner's TODO: "the arranger sounds different with SFZ". The SFZ engine loads each strip's instrument on the
    strip's channel, but playback numbered its own channels (skipping empty strips, or as a saved configuration
    had them), so a track could play another strip's SFZ, or a channel with none.
*/
class TrackChannelsTest : public juce::UnitTest
{
public:
    TrackChannelsTest() : juce::UnitTest (TrackChannelsTestValues::testName, TrackChannelsTestValues::testCategory) {}

    void runTest() override
    {
        checkClassicAfterEmptyStrip();
        checkArrangerAfterEmptyStrip();
        checkConfigurationMovesToStrip();
        checkRemovedTrackKeepsOthers();
        checkMelodicPickLeavesDrums();
    }

private:
    static TrackEntry makeEntry (TrackType type, int program, int note)
    {
        using namespace TrackChannelsTestValues;
        TrackEntry entry;
        entry.uuid = TrackEntry::generateUUID();
        entry.type = type;
        entry.originalBPM = styleTempo;
        entry.instrumentAssociated = program;
        entry.originalSequenceTicks.addEvent (juce::MidiMessage::noteOn (fileChannel, note, noteVelocity).withTimeStamp (noteOnSeconds));
        entry.originalSequenceTicks.addEvent (juce::MidiMessage::noteOff (fileChannel, note).withTimeStamp (noteOffSeconds));
        entry.originalSequenceTicks.updateMatchedPairs();
        return entry;
    }

    static juce::var slotJson (const juce::String& name, const juce::String& type, int program, const juce::String& uuid)
    {
        using namespace TrackChannelsTestValues;
        auto* slot = new juce::DynamicObject();
        slot->setProperty (StyleTrackJsonKeys::name, name);
        slot->setProperty (StyleTrackJsonKeys::type, type);
        slot->setProperty (StyleTrackJsonKeys::volume, stripVolume);
        slot->setProperty (StyleTrackJsonKeys::instrumentNumber, program);
        slot->setProperty (StyleTrackJsonKeys::uuid, uuid);
        return juce::var (slot);
    }

    static juce::var emptySlotJson()
    {
        using namespace TrackChannelsTestValues;
        return slotJson (StyleTrackJsonKeys::emptySlot, StyleTrackJsonKeys::emptySlot, noInstrument, StyleTrackJsonKeys::noTrackId);
    }

    /** A style whose slots are the given ones, the rest empty (the app always saves every slot). */
    static juce::var styleJson (const juce::Array<juce::var>& filledSlots)
    {
        using namespace TrackChannelsTestValues;
        juce::Array<juce::var> slots (filledSlots);
        while (slots.size() < CurrentStyleComponent::trackSlots)
            slots.add (emptySlotJson());

        auto* style = new juce::DynamicObject();
        style->setProperty (AllStylesJsonKeys::name, styleName);
        style->setProperty (AllStylesJsonKeys::bpm, styleTempo);
        style->setProperty (AllStylesJsonKeys::styleId, styleId);
        style->setProperty (AllStylesJsonKeys::tracks, slots);
        return juce::var (style);
    }

    /** The instrument the SFZ engine ends up with on a channel: strips load in order, the last one wins. */
    static int sfzInstrumentOn (const CurrentStyleComponent& panel, int channel)
    {
        int instrument = TrackChannelsTestValues::notFound;
        for (const auto& slot : panel.getTrackChannelInstruments())
            if (slot.channel == channel)
                instrument = slot.instrument;
        return instrument;
    }

    void checkClassicAfterEmptyStrip()
    {
        using namespace TrackChannelsTestValues;
        beginTest (classicAfterEmpty);

        auto piano = makeEntry (TrackType::Melodic, pianoProgram, pianoNote);
        auto bass  = makeEntry (TrackType::Melodic, bassProgram, bassNote);
        std::unordered_map<juce::Uuid, TrackEntry*> entries { { piano.uuid, &piano }, { bass.uuid, &bass } };
        CurrentStyleComponent panel (styleName, entries, {}, {});

        // What the player really sends (from its timer thread), not only the sequence it was given.
        juce::CriticalSection sentLock;
        int bassNoteChannel = notFound;
        panel.setMidiInjectCallback ([&] (const juce::MidiMessage& message)
        {
            const juce::ScopedLock lock (sentLock);
            if (message.isNoteOn() && message.getNoteNumber() == bassNote)
                bassNoteChannel = message.getChannel();
        });
        panel.loadJson (styleJson ({ slotJson (pianoName, TrackTypeNames::melodic, pianoProgram, piano.uuid.toString()),
                                     emptySlotJson(),
                                     slotJson (bassName, TrackTypeNames::melodic, bassProgram, bass.uuid.toString()) }));

        panel.startPlaying();
        const auto deadline = juce::Time::getMillisecondCounter() + noteWaitMs;
        for (;;)
        {
            {
                const juce::ScopedLock lock (sentLock);
                if (bassNoteChannel != notFound)
                    break;
            }
            if (juce::Time::getMillisecondCounter() > deadline)
                break;
            juce::Thread::sleep (pollMs);
        }
        panel.stopPlaying (false);

        const juce::ScopedLock lock (sentLock);
        expect (bassNoteChannel != notFound, noNoteOn);
        expectEquals (bassNoteChannel, panel.getAllTracks()[thirdSlot]->getChannel());
        expectEquals (sfzInstrumentOn (panel, bassNoteChannel), bassProgram);
    }

    void checkArrangerAfterEmptyStrip()
    {
        using namespace TrackChannelsTestValues;
        beginTest (arrangerAfterEmpty);

        auto piano = makeEntry (TrackType::Melodic, pianoProgram, pianoNote);
        auto bass  = makeEntry (TrackType::Melodic, bassProgram, bassNote);
        std::unordered_map<juce::Uuid, TrackEntry*> entries { { piano.uuid, &piano }, { bass.uuid, &bass } };
        CurrentStyleComponent panel (styleName, entries, {}, {});

        juce::CriticalSection sentLock;
        int bassProgramChannel = notFound;
        panel.setMidiInjectCallback ([&] (const juce::MidiMessage& message)
        {
            const juce::ScopedLock lock (sentLock);
            if (message.isProgramChange() && message.getProgramChangeNumber() == bassProgram)
                bassProgramChannel = message.getChannel();
        });
        panel.loadJson (styleJson ({ slotJson (pianoName, TrackTypeNames::melodic, pianoProgram, piano.uuid.toString()),
                                     emptySlotJson(),
                                     slotJson (bassName, TrackTypeNames::melodic, bassProgram, bass.uuid.toString()) }));
        panel.setArrangerModeEnabled (true);

        panel.startPlaying();
        panel.stopPlaying (false);

        const juce::ScopedLock lock (sentLock);
        expect (bassProgramChannel != notFound, noProgramChange);
        expectEquals (bassProgramChannel, panel.getAllTracks()[thirdSlot]->getChannel());
        expectEquals (sfzInstrumentOn (panel, bassProgramChannel), bassProgram);
    }

    void checkConfigurationMovesToStrip()
    {
        using namespace TrackChannelsTestValues;
        beginTest (configMovesToStrip);

        juce::OwnedArray<Track> strips;
        auto* strip = strips.add (new Track());
        strip->setUUID (juce::Uuid());
        strip->setChannel (stripChannel);

        ArrangerTrack track;
        track.id = strip->getUsedID().toString();
        track.channel = configChannel;
        track.pattern.push_back ({ atBeatZero, juce::MidiMessage::noteOn (configChannel, bassNote, noteVelocity) });
        ArrangerSection section;
        section.tracks.push_back (track);
        ArrangerStyle style;
        style.sections.push_back (section);

        CurrentStyleComponent::applyLiveTrackSettings (style, strips);

        const auto& moved = style.sections.front().tracks.front();
        expectEquals (moved.channel, stripChannel);
        expectEquals (moved.pattern.front().message.getChannel(), stripChannel);
    }

    void checkRemovedTrackKeepsOthers()
    {
        using namespace TrackChannelsTestValues;
        beginTest (removedKeepsOthers);

        auto piano = makeEntry (TrackType::Melodic, pianoProgram, pianoNote);
        auto bass  = makeEntry (TrackType::Melodic, bassProgram, bassNote);
        std::unordered_map<juce::Uuid, TrackEntry*> entries { { piano.uuid, &piano }, { bass.uuid, &bass } };
        CurrentStyleComponent panel (styleName, entries, {}, {});
        panel.loadJson (styleJson ({ slotJson (pianoName, TrackTypeNames::melodic, pianoProgram, piano.uuid.toString()),
                                     slotJson (bassName, TrackTypeNames::melodic, bassProgram, bass.uuid.toString()) }));

        panel.removingTrack (bass.uuid);

        const int pianoChannel = panel.getAllTracks()[firstSlot]->getChannel();
        expectEquals (sfzInstrumentOn (panel, pianoChannel), pianoProgram);
    }

    void checkMelodicPickLeavesDrums()
    {
        using namespace TrackChannelsTestValues;
        beginTest (melodicLeavesDrums);

        auto drums = makeEntry (TrackType::Percussion, noInstrument, drumNote);
        std::unordered_map<juce::Uuid, TrackEntry*> entries { { drums.uuid, &drums } };
        CurrentStyleComponent panel (styleName, entries, {}, {});
        panel.loadJson (styleJson ({ slotJson (drumsName, TrackTypeNames::percussion, noInstrument, drums.uuid.toString()) }));

        TrackChosenCallback pickTrack;
        panel.onRequestTrackSelectionFromTrack = [&pickTrack] (TrackChosenCallback onPicked) { pickTrack = std::move (onPicked); };
        int reportedChannel = notFound;
        panel.onTrackInstrumentChosen = [&reportedChannel] (int channel, int) { reportedChannel = channel; };

        auto* strip = panel.getAllTracks()[firstSlot];
        strip->requestTrackSelection();
        expect (pickTrack != nullptr);
        if (pickTrack != nullptr)
            pickTrack ({ bassName, juce::Uuid(), TrackTypeNames::melodic, bassProgram });

        expectNotEquals (strip->getChannel(), drumChannel);
        expectEquals (reportedChannel, strip->getChannel());
        expectNotEquals (strip->getChannel(), panel.getAllTracks()[secondSlot]->getChannel());
    }
};

static TrackChannelsTest trackChannelsTest;
