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
}

/** What an entry plays in a style: the General MIDI instrument it is assigned to, "N instruments" for several,
    nothing when it is not assigned there. */
juce::String sfzAssignmentText (const SFZLibraryData& data, const juce::String& styleId, const juce::String& entryId);

/** Import mappings' sub-page: a heading and an LCD list of the styles to import from; a click picks one. */
class SfzStylePicker : public juce::Component, public juce::ListBoxModel
{
public:
    /** Style ids and the names shown for them. */
    explicit SfzStylePicker (std::vector<std::pair<juce::String, juce::String>> idsAndNames);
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
    std::unique_ptr<InstrumentPicker> instrumentPage;
    std::unique_ptr<SfzStylePicker> stylePage;
    juce::String subPageTitle;
    float scale { StageMetrics::referenceScale };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SFZLibraryUI)
};
