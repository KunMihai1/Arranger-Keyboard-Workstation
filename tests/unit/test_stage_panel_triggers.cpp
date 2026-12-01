#include <JuceHeader.h>
#include "UI/Stage/StagePanel.h"
#include "Styles/SectionGroupComponent.h"
#include "Common/TriggerBindings.h"

/*  A trigger (PC key / piano key, spec 2026-12-01-assignable-triggers-design) fires the panel's own button, so it does
    exactly what a click does. Tempo -/+ step once per trigger (their buttons repeat while held); Start / Stop is Stop
    while the panel shows playing, else Start. */

namespace StagePanelTriggerTestValues
{
    const juce::String testName     = "StagePanel triggers";
    const juce::String testCategory = "Unit";

    const juce::String everyActionReachesItsButton = "every action reaches the same callback its panel button does";
    const juce::String tempoStepsOnce              = "Tempo + / - triggers step the tempo once and report it once each";
    const juce::String startStopFollowsPlaying     = "Start / Stop starts when stopped and stops when playing";
    const juce::String asleepPanelFiresNothing     = "a disabled (asleep: Log in / Home) panel fires nothing (review: Space started on Home)";

    constexpr double styleTempo  = 120.0;
    constexpr double fasterTempo = 121.0;
    constexpr double tolerance   = 0.0001;
    constexpr size_t oneReport   = 1;
    constexpr size_t twoReports  = 2;

    // Section numbers as the panel names them ("Var 2").
    constexpr int sectionOne   = 1;
    constexpr int sectionTwo   = 2;
    constexpr int sectionThree = 3;
    constexpr int sectionFour  = 4;

    const juce::String pagePrefix = "page:";
    const juce::String partLeft   = "part:left";
    const juce::String partRight  = "part:right";
    const juce::String reportArrow     = " -> ";
    const juce::String reportSeparator = ",";
}

using namespace StagePanelTriggerTestValues;

class StagePanelTriggerTest : public juce::UnitTest
{
    static juce::String numbered (const juce::String& prefix, int number) { return prefix + juce::String (number); }
    static juce::String pageReport (StagePage page)                     { return pagePrefix + juce::String (static_cast<int> (page)); }

    /** What each action must report, in the callback its own panel button calls. */
    static std::vector<std::pair<TriggerAction, juce::String>> expectedReports()
    {
        using Action = TriggerAction;
        namespace Names = SectionGroupNames;
        return {
            { Action::intro1, numbered (Names::introPrefix, sectionOne) },
            { Action::intro2, numbered (Names::introPrefix, sectionTwo) },
            { Action::intro3, numbered (Names::introPrefix, sectionThree) },
            { Action::var1, numbered (Names::variationPrefix, sectionOne) },
            { Action::var2, numbered (Names::variationPrefix, sectionTwo) },
            { Action::var3, numbered (Names::variationPrefix, sectionThree) },
            { Action::var4, numbered (Names::variationPrefix, sectionFour) },
            { Action::fill1, numbered (Names::fillPrefix, sectionOne) },
            { Action::fill2, numbered (Names::fillPrefix, sectionTwo) },
            { Action::fill3, numbered (Names::fillPrefix, sectionThree) },
            { Action::fill4, numbered (Names::fillPrefix, sectionFour) },
            { Action::breakSection, Names::breakButton },
            { Action::end1, numbered (Names::endingPrefix, sectionOne) },
            { Action::end2, numbered (Names::endingPrefix, sectionTwo) },
            { Action::end3, numbered (Names::endingPrefix, sectionThree) },
            { Action::start,     StagePanelNames::start },
            { Action::stop,      StagePanelNames::stop },
            { Action::syncStart, StagePanelNames::syncStart },
            { Action::autoFill,  StagePanelNames::autoFill },
            { Action::rec,       StagePanelNames::rec },
            { Action::partLeft,  partLeft },
            { Action::partRight, partRight },
            { Action::home,      pageReport (StagePage::home) },
            { Action::styles,    pageReport (StagePage::styles) },
            { Action::voices,    pageReport (StagePage::voices) },
            { Action::effects,   pageReport (StagePage::effects) },
            { Action::settings,  pageReport (StagePage::settings) },
            { Action::chords,    pageReport (StagePage::chords) },
            { Action::recorder,  StagePanelNames::file },
        };
    }

    static void listen (StagePanel& panel, juce::StringArray& reported)
    {
        panel.onSection   = [&reported] (const juce::String& sectionName) { reported.add (sectionName); };
        panel.onAutoFill  = [&reported] { reported.add (StagePanelNames::autoFill); };
        panel.onSyncStart = [&reported] { reported.add (StagePanelNames::syncStart); };
        panel.onRec       = [&reported] { reported.add (StagePanelNames::rec); };
        panel.onFile      = [&reported] { reported.add (StagePanelNames::file); };
        panel.onStart     = [&reported] { reported.add (StagePanelNames::start); };
        panel.onStop      = [&reported] { reported.add (StagePanelNames::stop); };
        panel.onPage      = [&reported] (StagePage page) { reported.add (pageReport (page)); };
        panel.onPart      = [&reported] (bool left) { reported.add (left ? partLeft : partRight); };
    }

public:
    StagePanelTriggerTest() : juce::UnitTest (testName, testCategory) {}

    void runTest() override
    {
        beginTest (everyActionReachesItsButton);
        for (const auto& [action, report] : expectedReports())
        {
            StagePanel panel { styleTempo };
            juce::StringArray reported;
            listen (panel, reported);
            panel.trigger (action);
            expect (reported == juce::StringArray (report), TriggerActions::info (action).id + reportArrow + reported.joinIntoString (reportSeparator));
        }

        beginTest (tempoStepsOnce);
        {
            StagePanel panel { styleTempo };
            std::vector<double> tempos;
            panel.screen().onTempoChanged = [&tempos] (double tempo) { tempos.push_back (tempo); };
            panel.trigger (TriggerAction::tempoUp);
            expect (! panel.isHoldingTempo());
            expect (tempos.size() == oneReport && std::abs (tempos.back() - fasterTempo) < tolerance);
            panel.trigger (TriggerAction::tempoDown);
            expect (tempos.size() == twoReports && std::abs (tempos.back() - styleTempo) < tolerance);
        }

        beginTest (startStopFollowsPlaying);
        {
            StagePanel panel { styleTempo };
            juce::StringArray reported;
            listen (panel, reported);
            panel.trigger (TriggerAction::startStop);
            panel.setPlaying (true);
            panel.trigger (TriggerAction::startStop);
            expect (reported == juce::StringArray (StagePanelNames::start, StagePanelNames::stop), reported.joinIntoString (reportSeparator));
        }

        beginTest (asleepPanelFiresNothing);
        {
            StagePanel panel { styleTempo };
            juce::StringArray reported;
            listen (panel, reported);
            std::vector<double> tempos;
            panel.screen().onTempoChanged = [&tempos] (double tempo) { tempos.push_back (tempo); };
            panel.setEnabled (false);
            for (const auto& [action, report] : expectedReports())
                panel.trigger (action);
            panel.trigger (TriggerAction::startStop);
            panel.trigger (TriggerAction::tempoUp);
            expect (reported.isEmpty(), reported.joinIntoString (reportSeparator));
            expect (tempos.empty());
        }
    }
};

static StagePanelTriggerTest stagePanelTriggerTest;
