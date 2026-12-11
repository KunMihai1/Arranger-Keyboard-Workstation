#include "SFZLibraryUI.h"
#include "PersistedKeys.h"
#include "UI/Voices/VoicesPageLayout.h"

#include <set>

namespace SfzLibraryLayout
{
    // Import mappings' style list, board px at scale 1: as wide as the instrument picker's search, eight LCD rows.
    constexpr int styleListWidth = 400;
    constexpr int headingToList  = 6;
    constexpr int visibleRows    = 8;
    constexpr int listPaddings   = 2;   // above and below the rows

    constexpr size_t oneInstrument = 1;   // more and the row says "N instruments"
    constexpr int    noProgram     = -1;  // the SFZ plays nothing in the open style: the picker marks no program
    constexpr int    searchToDrumKit = 12;   // the Drum kit button sits this far right of the picker's search box

    int scaled (int boardLength, float scale) { return juce::roundToInt (static_cast<float> (boardLength) * scale); }
}

namespace SfzLibraryStrings
{
    // A style without an id stores its mappings under this id in SFZLibrary.json: keep the text.
    const juce::String defaultStyleId   = "style_default";

    const juce::String title            = "SFZ library";
    const juce::String instrumentsSuffix = " instruments";

    const juce::String assignTitle      = "Assign ";
    const juce::String importTitle      = "Import mappings";
    const juce::String importHeading    = "Import mappings from";
    const juce::String importHint       = "click a style";

    const juce::String noFileMessage    = "Choose an SFZ in the list first";
    const juce::String playsWord        = " plays ";
    const juce::String inWord           = " in ";
    const juce::String nothingMessage   = "No other style has mappings to import";
    const juce::String importedInto     = "Mappings imported into ";
    const juce::String drumKitIn        = " is the drum kit in ";

    const juce::String chooseFileTitle  = "Select SFZ File";
    const juce::String sfzFilePattern   = "*.sfz";
}

//==============================================================================
juce::String sfzRowName (const SFZLibraryEntry& entry)
{
    const auto name = entry.sfzPath.isNotEmpty() ? entry.getFile().getFileName() : entry.name;
    return entry.isFileMissing() ? name + SfzLibraryText::fileMissing : name;
}

juce::Colour sfzRowInk (const SFZLibraryEntry& entry, bool selected)
{
    return entry.isFileMissing() ? StageLcd::alertColour (selected) : StageLcd::textColour (selected);
}

juce::String sfzAssignmentText (const SFZLibraryData& data, const juce::String& styleId, const juce::String& entryId)
{
    std::vector<int> programs;
    const auto style = data.styleMappings.find (styleId);
    if (style != data.styleMappings.end())
        for (const auto& [program, assignedEntry] : style->second)
            if (assignedEntry == entryId)
                programs.push_back (program);

    const auto kit = data.styleDrumKits.find (styleId);
    const bool isDrumKit = kit != data.styleDrumKits.end() && kit->second == entryId;
    const auto uses = programs.size() + (isDrumKit ? SfzLibraryLayout::oneInstrument : size_t {});

    if (uses == size_t {})
        return {};
    if (uses > SfzLibraryLayout::oneInstrument)
        return juce::String (static_cast<int> (uses)) + SfzLibraryStrings::instrumentsSuffix;
    if (isDrumKit)
        return SfzLibraryText::drumKitRow;
    const auto& names = getGMInstrumentNames();
    return juce::isPositiveAndBelow (programs.front(), names.size()) ? names[programs.front()] : juce::String (programs.front());
}

//==============================================================================
// SfzAssignPage

SfzAssignPage::SfzAssignPage (int currentProgram, bool isDrumKit) : InstrumentPicker (currentProgram)
{
    drumKitButton.setLedOn (isDrumKit);
    drumKitButton.onClick = [this] { chooseDrumKit(); };
    addAndMakeVisible (drumKitButton);
}

void SfzAssignPage::setScale (float newScale)
{
    scale = newScale;
    drumKitButton.setScale (scale);
    InstrumentPicker::setScale (scale);   // lays out again, the button too
}

void SfzAssignPage::chooseDrumKit()
{
    if (onDrumKitChosen)
        onDrumKitChosen();
}

bool SfzAssignPage::isDrumKitLit() const
{
    return drumKitButton.isLedOn();
}

void SfzAssignPage::resized()
{
    InstrumentPicker::resized();
    const auto search = instrumentPickerLayout (getLocalBounds(), scale).search;
    drumKitButton.setBounds (juce::Rectangle<float> (static_cast<float> (search.getRight()) + static_cast<float> (SfzLibraryLayout::searchToDrumKit) * scale,
                                                     static_cast<float> (search.getY()), drumKitButton.getExactWidth(),
                                                     static_cast<float> (search.getHeight())).toNearestInt());
}

//==============================================================================
// SfzStylePicker

SfzStylePicker::SfzStylePicker (std::vector<std::pair<juce::String, juce::String>> idsAndNames, const juce::String& headingText,
                                const juce::String& hintText, const juce::String& currentId)
    : styles (std::move (idsAndNames)), heading (headingText), hint (hintText), current (currentId)
{
    list.setModel (this);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.setOutlineThickness (int {});
    list.getViewport()->setScrollBarsShown (false, false, true, false);   // scrolls by wheel, as the LCD lists
    addAndMakeVisible (list);
    setScale (scale);
}

SfzStylePicker::~SfzStylePicker()
{
    list.setModel (nullptr);
}

void SfzStylePicker::setScale (float newScale)
{
    scale = newScale;
    list.setRowHeight (SfzLibraryLayout::scaled (StageMetrics::lcdRowHeight, scale));
    resized();
    repaint();
}

void SfzStylePicker::chooseRow (int row)
{
    if (juce::isPositiveAndBelow (row, static_cast<int> (styles.size())) && onChosen)
        onChosen (styles[static_cast<size_t> (row)].first);
}

int SfzStylePicker::getNumRows()
{
    return static_cast<int> (styles.size());
}

void SfzStylePicker::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool rowIsSelected)
{
    if (! juce::isPositiveAndBelow (row, static_cast<int> (styles.size())))
        return;
    const auto& [id, name] = styles[static_cast<size_t> (row)];
    const bool isCurrent = current.isNotEmpty() && id == current;
    StageLcd::paintRow (g, { width, height }, scale, name, isCurrent ? juce::String::fromUTF8 (SfzLibraryText::currentMarkUtf8) : juce::String(),
                        rowIsSelected || isCurrent);
}

void SfzStylePicker::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    chooseRow (row);
}

void SfzStylePicker::paint (juce::Graphics& g)
{
    using namespace SfzLibraryLayout;
    const auto headingArea = getLocalBounds().withWidth (scaled (styleListWidth, scale)).withHeight (scaled (StageMetrics::headingHeight, scale));
    StageLcd::paintHeading (g, headingArea.toFloat(), scale, heading, hint);
    StageLcd::paintPanel (g, list.getBounds().expanded (int {}, scaled (StageMetrics::lcdListPadding, scale)).toFloat(), scale);
}

void SfzStylePicker::resized()
{
    using namespace SfzLibraryLayout;
    auto area = getLocalBounds().withWidth (scaled (styleListWidth, scale));
    area.removeFromTop (scaled (StageMetrics::headingHeight + headingToList, scale));
    auto panel = area.removeFromTop (scaled (visibleRows * StageMetrics::lcdRowHeight + StageMetrics::lcdListPadding * listPaddings, scale));
    list.setBounds (panel.reduced (int {}, scaled (StageMetrics::lcdListPadding, scale)));
}

//==============================================================================
// SFZLibraryUI

SFZLibraryUI::SFZLibraryUI(SFZLibraryManager& managerRef) : manager(managerRef)
{
    libraryList.setModel(this);
    libraryList.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    libraryList.setOutlineThickness(int {});
    libraryList.getViewport()->setScrollBarsShown(false, false, true, false);   // scrolls by wheel, as the LCD lists
    addAndMakeVisible(libraryList);

    for (auto* button : { &addFileButton, &assignButton, &importConfigButton })
        addAndMakeVisible(*button);
    addFileButton.onClick      = [this] { addFileButtonClicked(); };
    assignButton.onClick       = [this] { assignToStyleTrack(); };
    importConfigButton.onClick = [this] { importMappings(); };
    setScale(scale);
}

SFZLibraryUI::~SFZLibraryUI()
{
    libraryList.setModel(nullptr);
}

void SFZLibraryUI::setScale (float newScale)
{
    scale = newScale;
    for (auto* button : { &addFileButton, &assignButton, &importConfigButton })
        button->setScale(scale);
    libraryList.setRowHeight(juce::roundToInt(static_cast<float>(StageMetrics::lcdRowHeight) * scale));
    if (instrumentPage)
        instrumentPage->setScale (scale);
    if (stylePage)
        stylePage->setScale (scale);
    resized();
    repaint();
}

void SFZLibraryUI::refresh()
{
    libraryList.updateContent();
    libraryList.repaint();
}

void SFZLibraryUI::selectRow (int row)
{
    libraryList.selectRow (row);
}

juce::String SFZLibraryUI::currentStyleId() const
{
    juce::String styleId = getCurrentStyleId ? getCurrentStyleId() : juce::String();
    return styleId.isEmpty() ? SfzLibraryStrings::defaultStyleId : styleId;
}

juce::String SFZLibraryUI::currentStyleName() const
{
    return getCurrentStyleName ? getCurrentStyleName() : StyleNames::defaultStyle;
}

void SFZLibraryUI::say (const juce::String& text)
{
    if (onMessage)
        onMessage (text);
}

void SFZLibraryUI::paint(juce::Graphics& g)
{
    const auto rects = sfzColumnLayout(getLocalBounds(), scale);
    StageLcd::paintHeading(g, rects.heading.toFloat(), scale, SfzLibraryStrings::title, {});
    StageLcd::paintPanel(g, rects.list.toFloat(), scale);
}

void SFZLibraryUI::resized()
{
    const auto rects = sfzColumnLayout(getLocalBounds(), scale);
    libraryList.setBounds(rects.list.reduced(int {}, juce::roundToInt(static_cast<float>(StageMetrics::lcdListPadding) * scale)));
    // Adjacent seg buttons, 6 apart, as the board (exact widths: the row does not drift)
    auto left = static_cast<float>(rects.buttonRow.getX());
    for (auto* button : { &addFileButton, &assignButton, &importConfigButton })
    {
        button->setBounds(juce::Rectangle<float>(left, static_cast<float>(rects.buttonRow.getY()), button->getExactWidth(),
                                                 static_cast<float>(rects.buttonRow.getHeight())).toNearestInt());
        left += button->getExactWidth() + static_cast<float>(VoicesPageMetrics::buttonGap) * scale;
    }
}

int SFZLibraryUI::getNumRows()
{
    return static_cast<int>(manager.getEntries().size());
}

void SFZLibraryUI::paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected)
{
    const auto& entries = manager.getEntries();
    if (! juce::isPositiveAndBelow(rowNumber, entries.size()))
        return;
    const auto& entry = entries[static_cast<size_t>(rowNumber)];
    StageLcd::paintRow(g, { width, height }, scale, sfzRowName(entry), sfzAssignmentText(manager.getData(), currentStyleId(), entry.id), rowIsSelected,
                       sfzRowInk(entry, rowIsSelected));
}

void SFZLibraryUI::listBoxItemClicked(int row, const juce::MouseEvent& event)
{
    if (! event.mods.isPopupMenu() || ! juce::isPositiveAndBelow(row, manager.getEntries().size()))
        return;
    // Remove (no board button): the row's menu, as the Style page's lists.
    juce::PopupMenu menu;
    const auto entryId = manager.getEntries()[static_cast<size_t>(row)].id;
    menu.addItem(SfzLibraryText::removeFile, [this, entryId]
    {
        const auto& entries = manager.getEntries();
        for (size_t entryIndex {}; entryIndex < entries.size(); ++entryIndex)
            if (entries[entryIndex].id == entryId)
            {
                removeEntry(static_cast<int>(entryIndex));
                return;
            }
    });
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&libraryList).withMousePosition());
}

//==============================================================================
// Sub-pages

juce::Component* SFZLibraryUI::getSubPage() const
{
    if (instrumentPage)
        return instrumentPage.get();
    return stylePage.get();
}

juce::String SFZLibraryUI::getSubPageTitle() const
{
    return subPageTitle;
}

void SFZLibraryUI::subPageOpened (const juce::String& title)
{
    subPageTitle = title;
    setScale (scale);
    if (onSubPageChanged)
        onSubPageChanged();
}

void SFZLibraryUI::closeSubPage()
{
    if (getSubPage() == nullptr)
        return;
    instrumentPage.reset();
    stylePage.reset();
    subPageTitle.clear();
    if (onSubPageChanged)
        onSubPageChanged();
}

void SFZLibraryUI::closeSubPageAfterClick()
{
    const juce::Component::SafePointer<SFZLibraryUI> safeThis (this);
    juce::MessageManager::callAsync ([safeThis]
    {
        if (safeThis != nullptr)
            safeThis->closeSubPage();
    });
}

void SFZLibraryUI::assignToStyleTrack()
{
    using namespace SfzLibraryStrings;
    const int selectedRow = libraryList.getSelectedRow();
    if (! juce::isPositiveAndBelow (selectedRow, manager.getEntries().size()))
    {
        say (noFileMessage);
        return;
    }

    const auto& entry = manager.getEntries()[static_cast<size_t> (selectedRow)];
    const auto entryId  = entry.id;
    const auto fileName = entry.sfzPath.isNotEmpty() ? entry.getFile().getFileName() : entry.name;
    const auto styleId  = currentStyleId();

    // The picker marks the program this SFZ already plays in the open style (the lowest: the map is unordered).
    int playing = SfzLibraryLayout::noProgram;
    const auto style = manager.getData().styleMappings.find (styleId);
    if (style != manager.getData().styleMappings.end())
        for (const auto& [program, assignedEntry] : style->second)
            if (assignedEntry == entryId && (playing == SfzLibraryLayout::noProgram || program < playing))
                playing = program;

    closeSubPage();
    instrumentPage = std::make_unique<SfzAssignPage> (playing, manager.getDrumKitEntryId (styleId) == entryId);
    instrumentPage->onChosen = [this, styleId, entryId, fileName] (int program)
    {
        manager.assignToStyleInstrument (styleId, program, entryId);
        if (onLibraryChanged) onLibraryChanged();
        libraryList.repaint();
        say (getGMInstrumentName (program) + playsWord + fileName + inWord + currentStyleName());
        closeSubPageAfterClick();
    };
    instrumentPage->onDrumKitChosen = [this, styleId, entryId, fileName]
    {
        manager.assignDrumKit (styleId, entryId);
        if (onLibraryChanged) onLibraryChanged();
        libraryList.repaint();
        say (fileName + drumKitIn + currentStyleName());
        closeSubPageAfterClick();
    };
    subPageOpened (assignTitle + fileName);
}

void SFZLibraryUI::addFileButtonClicked()
{
    fileChooser = std::make_unique<juce::FileChooser>(SfzLibraryStrings::chooseFileTitle, juce::File(), SfzLibraryStrings::sfzFilePattern);
    auto chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;

    fileChooser->launchAsync(chooserFlags, [this](const juce::FileChooser& chooser)
    {
        auto file = chooser.getResult();
        if (file.existsAsFile())
        {
            manager.addFile(file);
            libraryList.updateContent();
            if (onLibraryChanged) onLibraryChanged();
        }
    });
}

void SFZLibraryUI::removeEntry(int row)
{
    if (row >= int {} && row < (int)manager.getEntries().size())
    {
        manager.removeEntry(manager.getEntries()[static_cast<size_t>(row)].id);
        libraryList.deselectAllRows();
        libraryList.updateContent();
        libraryList.repaint();
        if (onLibraryChanged) onLibraryChanged();
    }
}

void SFZLibraryUI::importMappings()
{
    using namespace SfzLibraryStrings;
    const juce::String currentId = currentStyleId();

    // The styles to import from: every one with at least one mapping or a drum kit, other than the open style.
    std::set<juce::String> sourceIds;
    for (const auto& [styleId, mappings] : manager.getData().styleMappings)
        if (! mappings.empty())
            sourceIds.insert (styleId);
    for (const auto& [styleId, kitEntry] : manager.getData().styleDrumKits)
        sourceIds.insert (styleId);
    sourceIds.erase (currentId);

    std::vector<std::pair<juce::String, juce::String>> sourceStyles;
    for (const auto& styleId : sourceIds)
    {
        const auto name = getStyleNameForId ? getStyleNameForId (styleId) : juce::String();
        sourceStyles.push_back ({ styleId, name.isNotEmpty() ? name : styleId });
    }

    if (sourceStyles.empty())
    {
        say (nothingMessage);
        return;
    }
    std::sort (sourceStyles.begin(), sourceStyles.end(),   // the map is unordered: list by name
               [] (const auto& first, const auto& second) { return first.second.compareNatural (second.second) < int {}; });

    closeSubPage();
    stylePage = std::make_unique<SfzStylePicker> (std::move (sourceStyles), importHeading, importHint);
    stylePage->onChosen = [this, currentId] (const juce::String& sourceId)
    {
        manager.importMappingsFromStyle (sourceId, currentId);
        if (onLibraryChanged) onLibraryChanged();
        libraryList.repaint();
        say (importedInto + currentStyleName());
        closeSubPageAfterClick();
    };
    subPageOpened (importTitle);
}
