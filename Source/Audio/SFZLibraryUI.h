#pragma once

#include <JuceHeader.h>
#include "SFZlibrary.h"
#include "UI/Stage/StagePageWidgets.h"
#include "Styles/InstrumentPicker.h"

/*  The Voices page's SFZ library column (board StageRevised openPage=voices): the library as an LCD list (file name,
    and what it plays in the open style), Load SFZ... / Assign to style track... / Import mappings..., and Remove on
    a row's right-click menu. Assign and Import open a sub-page of the Voices page (owner, 2026-12-01): the Style
    page's instrument picker, or an LCD list of styles. The host shows it in place of the page's columns. */

namespace SfzLibraryText
{
    inline const char* const loadFileUtf8     = "Load SFZ\xe2\x80\xa6";
    inline const char* const assignToStyleUtf8 = "Assign to style track\xe2\x80\xa6";
    inline const char* const importConfigUtf8 = "Import mappings\xe2\x80\xa6";
    inline const juce::String removeFile      = "Remove";
    inline const juce::String drumKit         = "Drum kit (channel 10)";
    inline const juce::String drumKitRow      = "Drum kit";   ///< what the row says when the entry is the open style's kit
    inline const char* const  currentMarkUtf8 = "\xe2\x97\x82";   // U+25C2, as the instrument picker: the choice in use
    inline const juce::String fileMissing     = " (file missing)";   ///< after the name of an entry whose file is gone
}

/** A library row's name: the SFZ file's name, marked when the file was moved or deleted (the entry still assigns it,
    but nothing can load, owner 2026-12-02). */
juce::String sfzRowName (const SFZLibraryEntry& entry);
/** The row's text colour: red (StageLcd::alertColour) when its file was moved or deleted, else the LCD ink. */
juce::Colour sfzRowInk (const SFZLibraryEntry& entry, bool selected);

/** What an entry plays in a style: the General MIDI instrument it is assigned to, "Drum kit" when it is the style's
    kit, "N instruments" for several, nothing when it is not assigned there. */
juce::String sfzAssignmentText (const SFZLibraryData& data, const juce::String& styleId, const juce::String& entryId);

/** Assign's sub-page: the Style page's instrument picker, plus a "Drum kit (channel 10)" button beside its search box
    (lit when the SFZ already is the open style's kit). Drums have no program to pick, so the kit is a separate choice. */
class SfzAssignPage : public InstrumentPicker
{
public:
    SfzAssignPage (int currentProgram, bool isDrumKit);

    std::function<void()> onDrumKitChosen;

    void setScale (float newScale);   ///< the picker's and the button's
    void chooseDrumKit();             ///< what the button does
    bool isDrumKitLit() const;

    void resized() override;

private:
    SegButton drumKitButton { SfzLibraryText::drumKit, SegButton::Style::seg, true };
    float scale { StageMetrics::referenceScale };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SfzAssignPage)
};

/** A heading and an LCD list of named choices; a click picks one. Import mappings lists the styles to import from,
    the Style page's drum strip the drum kits (the current one marked). */
class SfzStylePicker : public juce::Component, public juce::ListBoxModel
{
public:
    /** Ids and the names shown for them; the row whose id is currentId is marked (none when it is empty). */
    SfzStylePicker (std::vector<std::pair<juce::String, juce::String>> idsAndNames, const juce::String& headingText,
                    const juce::String& hintText, const juce::String& currentId = {});
    ~SfzStylePicker() override;

    std::function<void (const juce::String& styleId)> onChosen;

    void setScale (float newScale);
    void chooseRow (int row);   ///< what a click on a row does

    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent& event) override;
    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    std::vector<std::pair<juce::String, juce::String>> styles;
    juce::String heading, hint, current;
    juce::ListBox list;
    float scale { StageMetrics::referenceScale };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SfzStylePicker)
};

class SFZLibraryUI : public juce::Component, public juce::ListBoxModel
{
public:
    SFZLibraryUI(SFZLibraryManager& managerRef);
    ~SFZLibraryUI() override;

    std::function<void()> onLibraryChanged;
    std::function<juce::String()> getCurrentStyleId;
    std::function<juce::String()> getCurrentStyleName;
    std::function<juce::String(const juce::String&)> getStyleNameForId; // optional: id → display name
    /** A result or a reason, for the panel screen. */
    std::function<void (const juce::String& text)> onMessage;
    /** A sub-page opened or closed: the host shows getSubPage() in place of the page's columns, or the columns again. */
    std::function<void()> onSubPageChanged;

    void setScale (float newScale);
    /** The library or the open style changed elsewhere: rows and assignments are read again. */
    void refresh();

    void selectRow (int row);
    /** What the buttons do: Assign opens the instrument picker for the selected SFZ, Import the list of styles. */
    void assignToStyleTrack();
    void importMappings();

    /** The open sub-page (owned here, placed by the host), or nullptr. */
    juce::Component* getSubPage() const;
    juce::String getSubPageTitle() const;
    void closeSubPage();

    void paint(juce::Graphics& g) override;
    void resized() override;

    int getNumRows() override;
    void paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent& event) override;

private:
    void addFileButtonClicked();
    void removeEntry(int row);
    juce::String currentStyleId() const;
    juce::String currentStyleName() const;
    void say (const juce::String& text);
    void subPageOpened (const juce::String& title);
    void closeSubPageAfterClick();   ///< not inside the sub-page's own click: it must not be deleted under itself

    SFZLibraryManager& manager;
    juce::ListBox libraryList;
    SegButton addFileButton      { juce::String::fromUTF8 (SfzLibraryText::loadFileUtf8), SegButton::Style::seg };
    SegButton assignButton       { juce::String::fromUTF8 (SfzLibraryText::assignToStyleUtf8), SegButton::Style::seg };
    SegButton importConfigButton { juce::String::fromUTF8 (SfzLibraryText::importConfigUtf8), SegButton::Style::seg };
    std::unique_ptr<juce::FileChooser> fileChooser;
    std::unique_ptr<SfzAssignPage> instrumentPage;
    std::unique_ptr<SfzStylePicker> stylePage;
    juce::String subPageTitle;
    float scale { StageMetrics::referenceScale };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SFZLibraryUI)
};
