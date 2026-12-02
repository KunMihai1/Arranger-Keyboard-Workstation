#include <JuceHeader.h>
#include "SFZlibrary.h"
#include "IOHelper.h"

/*
    SFZLibraryManager keeps the user's SFZ instrument library and the per-style "instrument number ->
    SFZ" assignments, and saves them to SFZLibrary.json. It had no tests; a mistake here silently plays
    the wrong instrument or loses the user's assignments. All files live in the temp folder.
*/
namespace SfzLibraryTestValues
{
    const juce::String testName     = "SFZLibraryManager";
    const juce::String testCategory = "Unit";

    const juce::String sfzExtension      = ".sfz";
    const juce::String jsonExtension     = ".json";
    const juce::String sfzFileContents   = "<region> sample=piano.wav";
    const juce::String missingSfzName    = "does-not-exist.sfz";
    const juce::String popStyle          = "Pop";
    const juce::String jazzStyle         = "Jazz";
    const juce::String emptyStyle        = "";
    const juce::String unknownEntryId    = "no-such-entry";
    const juce::String missingJsonName   = "no-such-sfz-library.json";
    const juce::String corruptJson       = "{ this is not json";
    const juce::String missingStyle      = "No such style";

    constexpr int pianoInstrument        = 0;     // General MIDI 1: Acoustic Grand Piano
    constexpr int bassInstrument         = 33;    // General MIDI 34: Electric Bass (finger)
    constexpr int lastGmInstrument       = 127;   // General MIDI 128: Gunshot
    constexpr int belowGmRange           = -1;
    constexpr int aboveGmRange           = 128;

    const juce::String firstGmName       = "Acoustic Grand Piano";
    const juce::String lastGmName        = "Gunshot";
    const juce::String outOfRangePrefix  = "Instrument ";

    constexpr size_t oneLibraryEntry     = 1;
    constexpr int    generalMidiInstrumentCount = 128;

    constexpr int drumChannel            = 10;    // General MIDI percussion
    constexpr int melodicChannel         = 1;
    constexpr int noInstrument           = -1;    // what a percussion strip asks for
    // A library file saved before drum kits existed: one entry, one mapping, no drum-kit key.
    const juce::String legacyJsonStart   = "{ \"library\": [ { \"id\": \"legacy-entry\", \"name\": \"Piano\", \"sfzPath\": \"";
    const juce::String legacyJsonEnd     = "\" } ], \"styleMappings\": { \"Pop\": { \"0\": \"legacy-entry\" } } }";
    const juce::String pathSeparator        = "\\";     // a Windows path inside a JSON string ...
    const juce::String jsonEscapedSeparator = "\\\\";   // ... needs its backslashes escaped
}

namespace SfzLibraryTestText
{
    const juce::String addTitle       = "addFile: a missing file is rejected, the same file is added once";
    const juce::String assignTitle    = "assignToStyleInstrument: rejects an empty style, out-of-range numbers and unknown entries";
    const juce::String removeTitle    = "removeEntry: drops the entry and every assignment to it";
    const juce::String clearTitle     = "clearStyleInstrumentAssignment: removes one assignment, and the style once empty";
    const juce::String importTitle    = "importMappingsFromStyle: copies onto the target, overwriting clashes";
    const juce::String roundTripTitle = "save then load restores the library and the assignments exactly";
    const juce::String gmNamesTitle   = "getGMInstrumentName: names 0 and 127, falls back outside the range";
    const juce::String badFileTitle   = "load: a missing or corrupt file gives an empty library, not stale data or a crash";
    const juce::String importNoOpTitle = "importMappingsFromStyle: a missing source or the same style changes nothing";
    const juce::String drumKitTitle    = "assignDrumKit: a style's kit plays on channel 10, invalid input is rejected, clear removes it";
    const juce::String drumRemoveTitle = "removeEntry: a drum kit using the entry is dropped";
    const juce::String drumImportTitle = "importMappingsFromStyle: copies the source's drum kit, even when it has no other mapping";
    const juce::String drumSaveTitle   = "save then load keeps drum kits; a file from before drum kits loads with none";
    const juce::String movedFileTitle  = "a moved or deleted SFZ file is reported missing, for the entry and for the strip that plays it";

    const juce::String presentFileMissing    = "an SFZ file that exists was reported missing";
    const juce::String movedFileNotReported  = "the strip's SFZ file is gone but was not reported";
    const juce::String unmappedReported      = "a strip with no SFZ assigned was reported as a missing file";
    const juce::String entryNotMarkedMissing = "the entry whose file is gone does not say so";

    const juce::String drumKitLost           = "the style's drum kit did not resolve to its SFZ file";
    const juce::String drumKitNotOnChannel   = "channel 10 should play the style's drum kit";
    const juce::String melodicLookupBroken   = "a melodic channel should still play its instrument mapping";
    const juce::String invalidDrumKitKept    = "an invalid drum kit was stored";
    const juce::String drumKitNotCleared     = "clearing the drum kit left it in place";
    const juce::String removedDrumKitKept    = "a drum kit still points at a removed entry";
    const juce::String drumKitNotImported    = "the source style's drum kit was not imported";
    const juce::String drumKitRoundTripLost  = "a drum kit changed between save and load";
    const juce::String legacyFileBroken      = "a library file without drum kits did not load as before";

    const juce::String missingFileAccepted   = "a missing file must not be added";
    const juce::String existingFileRejected  = "an existing SFZ file should get an id";
    const juce::String duplicateAddedTwice   = "adding the same file twice must return the same id, not a second entry";
    const juce::String unexpectedEntryCount  = "unexpected number of library entries";
    const juce::String validAssignmentLost   = "a valid assignment did not resolve to its SFZ file";
    const juce::String invalidAssignmentKept = "an invalid assignment was stored";
    const juce::String removedEntryStillUsed = "an assignment still points at a removed entry";
    const juce::String emptyStyleKept        = "a style with no assignments left should be dropped";
    const juce::String otherAssignmentLost   = "clearing one assignment removed another";
    const juce::String importMissing         = "an imported assignment is missing";
    const juce::String importDidNotOverwrite = "an imported assignment should overwrite the target's";
    const juce::String targetOnlyLost        = "the target's own other assignments must survive an import";
    const juce::String roundTripDiffers      = "a value changed between save and load";
    const juce::String gmNameWrong           = "wrong General MIDI name";
    const juce::String staleDataAfterBadLoad = "loading a missing or corrupt file kept old data";
    const juce::String noOpImportChanged     = "an import that should do nothing changed the assignments";
}

class SfzLibraryTest : public juce::UnitTest
{
public:
    SfzLibraryTest() : juce::UnitTest (SfzLibraryTestValues::testName, SfzLibraryTestValues::testCategory) {}

    void runTest() override
    {
        addingFilesKeepsOneEntryPerFile();
        assignmentsRejectInvalidInput();
        removingAnEntryDropsItsAssignments();
        clearingAnAssignmentDropsAnEmptyStyle();
        importingCopiesAndOverwrites();
        savingAndLoadingRoundTrips();
        generalMidiNamesCoverTheRange();
        loadingAMissingOrCorruptFileEmptiesTheLibrary();
        importingFromNowhereOrItselfChangesNothing();
        drumKitPlaysOnTheDrumChannel();
        removingAnEntryDropsItsDrumKit();
        importingCopiesTheDrumKit();
        drumKitsSurviveSaveAndOldFilesStillLoad();
        aMovedFileIsReportedMissing();
    }

    /*  Owner, 2026-12-02: "it says no SFZ assigned to Electric Guitar (clean)" while the library showed one. The
        entry pointed at the SFZ's old folder (the library had moved), so nothing loaded and nothing said why. */
    void aMovedFileIsReportedMissing()
    {
        using namespace SfzLibraryTestValues;
        using namespace SfzLibraryTestText;
        beginTest (movedFileTitle);

        SFZLibraryManager library;
        juce::File movedFile;
        {
            TemporarySfz guitar;
            movedFile = guitar.get();
            library.assignToStyleInstrument (popStyle, pianoInstrument, library.addFile (movedFile));
            expect (library.getMissingSfzForStrip (popStyle, melodicChannel, pianoInstrument) == juce::File(), presentFileMissing);
            expect (! library.getEntries().front().isFileMissing(), presentFileMissing);
        }   // the temporary file is deleted here: the entry now points at nothing

        expect (library.getMissingSfzForStrip (popStyle, melodicChannel, pianoInstrument) == movedFile, movedFileNotReported);
        expect (library.getEntries().front().isFileMissing(), entryNotMarkedMissing);
        expect (library.getMissingSfzForStrip (popStyle, melodicChannel, bassInstrument) == juce::File(), unmappedReported);
        expect (library.getMissingSfzForStrip (popStyle, drumChannel, noInstrument) == juce::File(), unmappedReported);
    }

private:
    // An SFZ file that exists for the duration of one test.
    struct TemporarySfz
    {
        juce::TemporaryFile file { SfzLibraryTestValues::sfzExtension };
        TemporarySfz() { file.getFile().replaceWithText (SfzLibraryTestValues::sfzFileContents); }
        juce::File get() const { return file.getFile(); }
    };

    void addingFilesKeepsOneEntryPerFile()
    {
        using namespace SfzLibraryTestValues;
        using namespace SfzLibraryTestText;
        beginTest (addTitle);

        SFZLibraryManager library;
        const auto missing = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (missingSfzName);
        expect (library.addFile (missing).isEmpty(), missingFileAccepted);

        TemporarySfz piano;
        const auto firstId = library.addFile (piano.get());
        expect (firstId.isNotEmpty(), existingFileRejected);
        expect (library.addFile (piano.get()) == firstId, duplicateAddedTwice);
        expect (library.getEntries().size() == oneLibraryEntry, unexpectedEntryCount);
    }

    void assignmentsRejectInvalidInput()
    {
        using namespace SfzLibraryTestValues;
        using namespace SfzLibraryTestText;
        beginTest (assignTitle);

        SFZLibraryManager library;
        TemporarySfz piano;
        const auto pianoId = library.addFile (piano.get());

        library.assignToStyleInstrument (popStyle, pianoInstrument, pianoId);
        expect (library.getSfzForStyleInstrument (popStyle, pianoInstrument) == piano.get(), validAssignmentLost);

        library.assignToStyleInstrument (emptyStyle, pianoInstrument, pianoId);
        library.assignToStyleInstrument (popStyle, belowGmRange, pianoId);
        library.assignToStyleInstrument (popStyle, aboveGmRange, pianoId);
        library.assignToStyleInstrument (popStyle, bassInstrument, unknownEntryId);

        expect (library.getSfzForStyleInstrument (emptyStyle, pianoInstrument) == juce::File(), invalidAssignmentKept);
        expect (library.getSfzForStyleInstrument (popStyle, belowGmRange) == juce::File(), invalidAssignmentKept);
        expect (library.getSfzForStyleInstrument (popStyle, aboveGmRange) == juce::File(), invalidAssignmentKept);
        expect (library.getSfzForStyleInstrument (popStyle, bassInstrument) == juce::File(), invalidAssignmentKept);
    }

    void removingAnEntryDropsItsAssignments()
    {
        using namespace SfzLibraryTestValues;
        using namespace SfzLibraryTestText;
        beginTest (removeTitle);

        SFZLibraryManager library;
        TemporarySfz piano, bass;
        const auto pianoId = library.addFile (piano.get());
        const auto bassId  = library.addFile (bass.get());
        library.assignToStyleInstrument (popStyle, pianoInstrument, pianoId);
        library.assignToStyleInstrument (jazzStyle, pianoInstrument, pianoId);
        library.assignToStyleInstrument (jazzStyle, bassInstrument, bassId);

        library.removeEntry (pianoId);

        expect (library.getEntryById (pianoId) == nullptr, removedEntryStillUsed);
        expect (library.getSfzForStyleInstrument (jazzStyle, pianoInstrument) == juce::File(), removedEntryStillUsed);
        expect (library.getSfzForStyleInstrument (jazzStyle, bassInstrument) == bass.get(), otherAssignmentLost);
        expect (library.getData().styleMappings.find (popStyle) == library.getData().styleMappings.end(), emptyStyleKept);
    }

    void clearingAnAssignmentDropsAnEmptyStyle()
    {
        using namespace SfzLibraryTestValues;
        using namespace SfzLibraryTestText;
        beginTest (clearTitle);

        SFZLibraryManager library;
        TemporarySfz piano, bass;
        const auto pianoId = library.addFile (piano.get());
        const auto bassId  = library.addFile (bass.get());
        library.assignToStyleInstrument (popStyle, pianoInstrument, pianoId);
        library.assignToStyleInstrument (popStyle, bassInstrument, bassId);

        library.clearStyleInstrumentAssignment (popStyle, pianoInstrument);
        expect (library.getSfzForStyleInstrument (popStyle, pianoInstrument) == juce::File(), invalidAssignmentKept);
        expect (library.getSfzForStyleInstrument (popStyle, bassInstrument) == bass.get(), otherAssignmentLost);

        library.clearStyleInstrumentAssignment (popStyle, bassInstrument);
        expect (library.getData().styleMappings.find (popStyle) == library.getData().styleMappings.end(), emptyStyleKept);
    }

    void importingCopiesAndOverwrites()
    {
        using namespace SfzLibraryTestValues;
        using namespace SfzLibraryTestText;
        beginTest (importTitle);

        SFZLibraryManager library;
        TemporarySfz pianoA, pianoB, bass;
        const auto pianoAId = library.addFile (pianoA.get());
        const auto pianoBId = library.addFile (pianoB.get());
        const auto bassId   = library.addFile (bass.get());

        library.assignToStyleInstrument (popStyle, pianoInstrument, pianoAId);
        library.assignToStyleInstrument (jazzStyle, pianoInstrument, pianoBId);
        library.assignToStyleInstrument (jazzStyle, bassInstrument, bassId);

        library.importMappingsFromStyle (jazzStyle, popStyle);

        expect (library.getSfzForStyleInstrument (popStyle, bassInstrument) == bass.get(), importMissing);
        expect (library.getSfzForStyleInstrument (popStyle, pianoInstrument) == pianoB.get(), importDidNotOverwrite);
        expect (library.getSfzForStyleInstrument (jazzStyle, pianoInstrument) == pianoB.get(), targetOnlyLost);
    }

    void savingAndLoadingRoundTrips()
    {
        using namespace SfzLibraryTestValues;
        using namespace SfzLibraryTestText;
        beginTest (roundTripTitle);

        TemporarySfz piano, bass;
        juce::TemporaryFile libraryFile { jsonExtension };

        SFZLibraryManager saved;
        const auto pianoId = saved.addFile (piano.get());
        const auto bassId  = saved.addFile (bass.get());
        saved.assignToStyleInstrument (popStyle, pianoInstrument, pianoId);
        saved.assignToStyleInstrument (jazzStyle, lastGmInstrument, bassId);
        saved.save (libraryFile.getFile());

        SFZLibraryManager loaded;
        loaded.load (libraryFile.getFile());
        loaded.load (libraryFile.getFile());   // loading again must not duplicate anything

        expect (loaded.getEntries().size() == saved.getEntries().size(), unexpectedEntryCount);
        for (const auto& entry : saved.getEntries())
        {
            const auto* restored = loaded.getEntryById (entry.id);
            expect (restored != nullptr && restored->name == entry.name && restored->sfzPath == entry.sfzPath, roundTripDiffers);
        }
        expect (loaded.getSfzForStyleInstrument (popStyle, pianoInstrument) == piano.get(), roundTripDiffers);
        expect (loaded.getSfzForStyleInstrument (jazzStyle, lastGmInstrument) == bass.get(), roundTripDiffers);
        expect (loaded.getData().styleMappings.size() == saved.getData().styleMappings.size(), roundTripDiffers);
    }

    void generalMidiNamesCoverTheRange()
    {
        using namespace SfzLibraryTestValues;
        using namespace SfzLibraryTestText;
        beginTest (gmNamesTitle);

        expect (getGMInstrumentName (pianoInstrument) == firstGmName, gmNameWrong);
        expect (getGMInstrumentName (lastGmInstrument) == lastGmName, gmNameWrong);
        expect (getGMInstrumentName (belowGmRange).startsWith (outOfRangePrefix), gmNameWrong);
        expect (getGMInstrumentName (aboveGmRange).startsWith (outOfRangePrefix), gmNameWrong);
        expect (getGMInstrumentNames().size() == generalMidiInstrumentCount, gmNameWrong);
    }
    void loadingAMissingOrCorruptFileEmptiesTheLibrary()
    {
        using namespace SfzLibraryTestValues;
        using namespace SfzLibraryTestText;
        beginTest (badFileTitle);

        TemporarySfz piano;
        SFZLibraryManager library;
        library.assignToStyleInstrument (popStyle, pianoInstrument, library.addFile (piano.get()));

        library.load (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (missingJsonName));
        expect (library.getEntries().empty() && library.getData().styleMappings.empty(), staleDataAfterBadLoad);

        library.assignToStyleInstrument (popStyle, pianoInstrument, library.addFile (piano.get()));
        juce::TemporaryFile corruptFile { jsonExtension };
        corruptFile.getFile().replaceWithText (corruptJson);
        library.load (corruptFile.getFile());
        expect (library.getEntries().empty() && library.getData().styleMappings.empty(), staleDataAfterBadLoad);
    }

    void importingFromNowhereOrItselfChangesNothing()
    {
        using namespace SfzLibraryTestValues;
        using namespace SfzLibraryTestText;
        beginTest (importNoOpTitle);

        TemporarySfz piano;
        SFZLibraryManager library;
        library.assignToStyleInstrument (popStyle, pianoInstrument, library.addFile (piano.get()));
        const auto before = library.getData().styleMappings;

        library.importMappingsFromStyle (missingStyle, popStyle);
        library.importMappingsFromStyle (popStyle, popStyle);

        expect (library.getData().styleMappings == before, noOpImportChanged);
        expect (library.getData().styleMappings.find (missingStyle) == library.getData().styleMappings.end(), noOpImportChanged);
    }

    void drumKitPlaysOnTheDrumChannel()
    {
        using namespace SfzLibraryTestValues;
        using namespace SfzLibraryTestText;
        beginTest (drumKitTitle);

        SFZLibraryManager library;
        TemporarySfz piano, darbuka;
        const auto pianoId   = library.addFile (piano.get());
        const auto darbukaId = library.addFile (darbuka.get());
        library.assignToStyleInstrument (popStyle, pianoInstrument, pianoId);
        library.assignDrumKit (popStyle, darbukaId);

        expect (library.getDrumKitForStyle (popStyle) == darbuka.get(), drumKitLost);
        expect (library.getDrumKitEntryId (popStyle) == darbukaId, drumKitLost);
        expect (library.getSfzForStrip (popStyle, drumChannel, noInstrument) == darbuka.get(), drumKitNotOnChannel);
        expect (library.getSfzForStrip (popStyle, drumChannel, pianoInstrument) == darbuka.get(), drumKitNotOnChannel);
        expect (library.getSfzForStrip (popStyle, melodicChannel, pianoInstrument) == piano.get(), melodicLookupBroken);
        expect (library.getSfzForStrip (jazzStyle, drumChannel, noInstrument) == juce::File(), invalidDrumKitKept);

        library.assignDrumKit (emptyStyle, darbukaId);
        library.assignDrumKit (jazzStyle, unknownEntryId);
        expect (library.getDrumKitForStyle (emptyStyle) == juce::File(), invalidDrumKitKept);
        expect (library.getDrumKitForStyle (jazzStyle) == juce::File(), invalidDrumKitKept);

        library.clearDrumKit (popStyle);
        expect (library.getDrumKitForStyle (popStyle) == juce::File(), drumKitNotCleared);
        expect (library.getSfzForStrip (popStyle, melodicChannel, pianoInstrument) == piano.get(), melodicLookupBroken);
    }

    void removingAnEntryDropsItsDrumKit()
    {
        using namespace SfzLibraryTestValues;
        using namespace SfzLibraryTestText;
        beginTest (drumRemoveTitle);

        SFZLibraryManager library;
        TemporarySfz darbuka, rock;
        const auto darbukaId = library.addFile (darbuka.get());
        const auto rockId    = library.addFile (rock.get());
        library.assignDrumKit (popStyle, darbukaId);
        library.assignDrumKit (jazzStyle, rockId);

        library.removeEntry (darbukaId);

        expect (library.getDrumKitForStyle (popStyle) == juce::File(), removedDrumKitKept);
        expect (library.getData().styleDrumKits.find (popStyle) == library.getData().styleDrumKits.end(), removedDrumKitKept);
        expect (library.getDrumKitForStyle (jazzStyle) == rock.get(), otherAssignmentLost);
    }

    void importingCopiesTheDrumKit()
    {
        using namespace SfzLibraryTestValues;
        using namespace SfzLibraryTestText;
        beginTest (drumImportTitle);

        SFZLibraryManager library;
        TemporarySfz piano, darbuka;
        const auto pianoId   = library.addFile (piano.get());
        const auto darbukaId = library.addFile (darbuka.get());
        library.assignDrumKit (jazzStyle, darbukaId);              // the source has only a drum kit
        library.assignToStyleInstrument (popStyle, pianoInstrument, pianoId);

        library.importMappingsFromStyle (jazzStyle, popStyle);

        expect (library.getDrumKitForStyle (popStyle) == darbuka.get(), drumKitNotImported);
        expect (library.getSfzForStyleInstrument (popStyle, pianoInstrument) == piano.get(), targetOnlyLost);
    }

    void drumKitsSurviveSaveAndOldFilesStillLoad()
    {
        using namespace SfzLibraryTestValues;
        using namespace SfzLibraryTestText;
        beginTest (drumSaveTitle);

        TemporarySfz piano, darbuka;
        juce::TemporaryFile libraryFile { jsonExtension };

        SFZLibraryManager saved;
        saved.assignToStyleInstrument (popStyle, pianoInstrument, saved.addFile (piano.get()));
        saved.assignDrumKit (popStyle, saved.addFile (darbuka.get()));
        saved.save (libraryFile.getFile());

        SFZLibraryManager loaded;
        loaded.assignDrumKit (jazzStyle, loaded.addFile (piano.get()));   // stale data a load must replace
        loaded.load (libraryFile.getFile());
        expect (loaded.getDrumKitForStyle (popStyle) == darbuka.get(), drumKitRoundTripLost);
        expect (loaded.getData().styleDrumKits.size() == saved.getData().styleDrumKits.size(), drumKitRoundTripLost);

        juce::TemporaryFile legacyFile { jsonExtension };
        const auto escapedPath = piano.get().getFullPathName().replace (pathSeparator, jsonEscapedSeparator);
        legacyFile.getFile().replaceWithText (legacyJsonStart + escapedPath + legacyJsonEnd);
        loaded.load (legacyFile.getFile());
        expect (loaded.getData().styleDrumKits.empty(), legacyFileBroken);
        expect (loaded.getSfzForStyleInstrument (popStyle, pianoInstrument) == piano.get(), legacyFileBroken);
    }
};

static SfzLibraryTest sfzLibraryTest;
