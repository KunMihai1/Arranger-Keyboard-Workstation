#include "ControlsView.h"
#include "StageFonts.h"
#include "Common/AppColours.h"
#include "Common/HelperFunctions.h"

namespace
{
    namespace Text
    {
        const char* const  introVariationUtf8 = "Intro \xc2\xb7 Variation";
        const char* const  fillBreakEndUtf8   = "Fill \xc2\xb7 Break \xc2\xb7 End";
        const juce::String transport          = "Transport";
        const char* const  partsPagesUtf8     = "Parts \xc2\xb7 Pages";
        const juce::String actionHeader       = "Action";
        const juce::String pcKeyHeader        = "PC key";
        const juce::String pianoHeader        = "Piano";
        const char* const  hintUtf8 = "To change a key: click its box, then press the PC key or play the piano key you want "
                                      "\xc2\xb7 Right-click: remove \xc2\xb7 Esc: cancel \xc2\xb7 a piano key used here plays no note";
        const juce::String resetToDefaults    = "Reset to defaults";
        const char* const  emptyBoxUtf8       = "\xe2\x80\x94";          // em dash
        const char* const  pressUtf8          = "Press\xe2\x80\xa6";
        const char* const  playUtf8           = "Play\xe2\x80\xa6";
        const juce::String spaceKey           = "Space";
        const juce::String pcKeyboard         = "PC keyboard";
        const juce::String noKeyboardMessage  = "Piano keys need a MIDI keyboard: choose it in Settings, then Play";
        const juce::String nowFires           = " now fires ";
        const juce::String noLongerStart      = " (no longer ";
        const juce::String noLongerEnd        = ")";
        const char* const  andSeparatorUtf8   = " \xc2\xb7 ";
        const juce::String noLongerPlays      = " no longer plays a note";
    }

    // Board StageControls at scale 1, in the page content area.
    namespace Board
    {
        constexpr int   columnCount      = 4;
        constexpr int   columnGapCount   = 3;
        constexpr float columnGap        = 28.0f;
        constexpr float headingHeight    = 16.0f;
        constexpr float headerTop        = 18.0f;
        constexpr float headerHeight     = 16.0f;
        constexpr float rowsTop          = 36.0f;
        constexpr float rowPitch         = 24.0f;    // a 1 px line and a 23 px row
        constexpr float rowLine          = 1.0f;
        constexpr float rowSidePadding   = 2.0f;
        constexpr float keycapColumn     = 64.0f;
        constexpr float noteColumn       = 46.0f;
        constexpr float gridGap          = 8.0f;
        constexpr float boxHeight        = 16.0f;
        constexpr float bottomRowHeight  = 22.0f;
        constexpr float headingRuleGap   = 10.0f;
        constexpr float bottomRuleGap    = 14.0f;
        constexpr float keycapMinWidth   = 22.0f;
        constexpr float keycapPadding    = 6.0f;
        constexpr float keycapRadius     = 3.0f;
        constexpr float keycapDrop       = 2.0f;
        constexpr float noteMinWidth     = 34.0f;
        constexpr float notePadding      = 5.0f;
        constexpr float noteRadius       = 2.0f;
        constexpr float borderWidth      = 1.0f;
        constexpr float dashLength       = 3.0f;
        constexpr float learnGlowRadius  = 6.0f;

        // Fonts (CSS px, letter spacing em): .silk, .silk-dim, .ctl-name, .keycap, .note
        constexpr float silkSize       = 10.0f;
        constexpr float silkSpacing    = 0.12f;
        constexpr float dimSpacing     = 0.1f;
        constexpr float nameSize       = 11.0f;
        constexpr float nameSpacing    = 0.08f;
        constexpr float keycapSpacing  = 0.06f;
        constexpr float noteSize       = 12.0f;
        constexpr float dimmedPianoAlpha = 0.4f;   // the PC keyboard plays: no piano keys
    }

    constexpr bool semiBold = true;
    constexpr bool medium   = false;
    constexpr float halves  = 2.0f;

    juce::String groupTitle (TriggerGroup group)
    {
        switch (group)
        {
            case TriggerGroup::introVariation: return juce::String::fromUTF8 (Text::introVariationUtf8);
            case TriggerGroup::fillBreakEnd:   return juce::String::fromUTF8 (Text::fillBreakEndUtf8);
            case TriggerGroup::transport:      return Text::transport;
            case TriggerGroup::partsPages:     return juce::String::fromUTF8 (Text::partsPagesUtf8);
        }
        return {};
    }

    juce::String keyText (const juce::KeyPress& key)
    {
        if (key.getKeyCode() == juce::KeyPress::spaceKey && key.getModifiers().withoutMouseButtons() == juce::ModifierKeys())
            return Text::spaceKey;
        return key.getTextDescription().toUpperCase();
    }

    juce::Font silk (float scale)       { return StageFonts::silkscreen (Board::silkSize * scale, semiBold, Board::silkSpacing); }
    juce::Font silkDim (float scale)    { return StageFonts::silkscreen (Board::silkSize * scale, medium, Board::dimSpacing); }
    juce::Font nameFont (float scale)   { return StageFonts::silkscreen (Board::nameSize * scale, semiBold, Board::nameSpacing); }
    juce::Font keycapFont (float scale) { return StageFonts::silkscreen (Board::silkSize * scale, semiBold, Board::keycapSpacing); }
    juce::Font noteFont (float scale)   { return StageFonts::lcd (Board::noteSize * scale); }

    float textWidth (const juce::Font& font, const juce::String& text)
    {
        return std::ceil (juce::GlyphArrangement::getStringWidth (font, text));
    }
}

//==============================================================================
namespace ControlsLayout
{
    const Row& Layout::rowFor (TriggerAction action) const
    {
        for (const auto& row : rows)
            if (row.action == action)
                return row;
        jassertfalse;   // every action has a row
        return rows.front();
    }

    Layout compute (juce::Rectangle<int> contentArea, float scale)
    {
        using namespace Board;
        Layout layout;
        const auto area = contentArea.toFloat();
        const auto columnWidth = (area.getWidth() - columnGap * scale * static_cast<float> (columnGapCount))
                                 / static_cast<float> (columnCount);

        std::array<int, columnCount> rowsInColumn {};
        for (int columnIndex {}; columnIndex < columnCount; ++columnIndex)
        {
            const auto left = area.getX() + static_cast<float> (columnIndex) * (columnWidth + columnGap * scale);
            const auto column = juce::Rectangle<float> (left, area.getY(), columnWidth, area.getHeight());
            layout.columns.push_back (column.toNearestInt());
            layout.headings.push_back (column.withHeight (headingHeight * scale).toNearestInt());
            layout.headers.push_back (column.withY (area.getY() + headerTop * scale).withHeight (headerHeight * scale).toNearestInt());
        }

        for (const auto& entry : TriggerActions::all())
        {
            const auto columnIndex = static_cast<size_t> (entry.group);
            const auto left = area.getX() + static_cast<float> (columnIndex) * (columnWidth + columnGap * scale);
            const auto top = area.getY() + (rowsTop + rowPitch * static_cast<float> (rowsInColumn[columnIndex]++)) * scale;
            const auto box = juce::Rectangle<float> (left, top, columnWidth, rowPitch * scale);
            const auto boxTop = top + (rowLine + (rowPitch - rowLine - boxHeight) / halves) * scale;
            const auto noteLeft = box.getRight() - (rowSidePadding + noteColumn) * scale;
            const auto keycapLeft = noteLeft - (gridGap + keycapColumn) * scale;

            Row row;
            row.action = entry.action;
            row.box = box.toNearestInt();
            row.name = juce::Rectangle<float> (left + rowSidePadding * scale, top + rowLine * scale,
                                               keycapLeft - gridGap * scale - (left + rowSidePadding * scale),
                                               (rowPitch - rowLine) * scale).toNearestInt();
            row.keycapColumn = juce::Rectangle<float> (keycapLeft, boxTop, keycapColumn * scale, boxHeight * scale).toNearestInt();
            row.noteColumn = juce::Rectangle<float> (noteLeft, boxTop, noteColumn * scale, boxHeight * scale).toNearestInt();
            layout.rows.push_back (row);
        }

        layout.bottomRow = area.withTop (area.getBottom() - bottomRowHeight * scale).toNearestInt();
        return layout;
    }
}

//==============================================================================
namespace ReadoutBoard
{
    constexpr float width    = 170.0f;
    constexpr float height   = 22.0f;
    constexpr float padding  = 8.0f;
    constexpr float radius   = 2.0f;
    constexpr float textSize = 13.0f;
}

LcdReadout::LcdReadout()
{
    setInterceptsMouseClicks (false, false);
    setScale (scale);
}

void LcdReadout::setText (const juce::String& newText)
{
    text = newText;
    repaint();
}

void LcdReadout::setScale (float newScale)
{
    scale = newScale;
    setSize (juce::roundToInt (ReadoutBoard::width * scale), juce::roundToInt (ReadoutBoard::height * scale));
}

void LcdReadout::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (StagePalette::lcd);
    g.fillRoundedRectangle (bounds, ReadoutBoard::radius * scale);
    g.setColour (StagePalette::lcdInk);
    g.setFont (StageFonts::lcd (ReadoutBoard::textSize * scale));
    g.drawText (text, bounds.reduced (ReadoutBoard::padding * scale, float {}), juce::Justification::centredLeft, true);
}

//==============================================================================
ControlsView::ControlsView (TriggerBindings& bindingsToEdit)
    : bindings (bindingsToEdit), resetButton (Text::resetToDefaults, SegButton::Style::seg)
{
    setWantsKeyboardFocus (true);
    resetButton.onClick = [this] { resetToDefaults(); };
    addAndMakeVisible (resetButton);
}

ControlsView::~ControlsView()
{
    cancelLearn();
}

void ControlsView::setKeyboard (const juce::String& keyboardName)
{
    keyboard = keyboardName;
    if (keyboard.isEmpty() && learning.has_value() && learning->input == Input::pianoKey)
        cancelLearn();
    repaint();
}

juce::String ControlsView::keyboardLabel() const
{
    return keyboard.isNotEmpty() ? keyboard : Text::pcKeyboard;
}

void ControlsView::setScale (float newScale)
{
    scale = newScale;
    resetButton.setScale (scale);
    resized();
    repaint();
}

//==============================================================================
void ControlsView::beginLearn (TriggerAction action, Input input)
{
    cancelLearn();

    if (input == Input::pianoKey && keyboard.isEmpty())
    {
        if (onMessage)
            onMessage (Text::noKeyboardMessage);
        return;
    }

    learning = Learning { action, input };
    if (isShowing())
        grabKeyboardFocus();   // Esc cancels the learn (and, learning a piano key, PC keys fire nothing meanwhile)
    if (input == Input::pianoKey && beginNoteLearn)
    {
        beginNoteLearn ([this, aliveToken = std::weak_ptr<bool> (alive), generation = ++learnGeneration] (int note)
        {
            if (! aliveToken.expired() && generation == learnGeneration)   // not a late note for an earlier learn
                noteLearned (note);
        });
    }
    repaint();
}

void ControlsView::cancelLearn()
{
    if (learning.has_value() && learning->input == Input::pianoKey && cancelNoteLearn)
        cancelNoteLearn();
    finishLearning();
}

void ControlsView::finishLearning()
{
    if (! learning.has_value())
        return;
    learning.reset();
    repaint();
}

bool ControlsView::isLearning() const { return learning.has_value(); }

bool ControlsView::keyPressed (const juce::KeyPress& key)
{
    if (! learning.has_value())
        return key.getKeyCode() == learnedKeyStillDown;   // the key just learned, repeating: kept here; others go on

    if (key == juce::KeyPress::escapeKey)
    {
        cancelLearn();
        return true;
    }

    if (learning->input != Input::pcKey)
        return true;   // waiting for a piano key: a PC key must not fire a trigger meanwhile

    const auto action = learning->action;
    finishLearning();
    const auto displaced = bindings.bindKey (action, key);
    learnedKeyStillDown = key.getKeyCode();
    bound (action, displaced, keyText (key), isNoteKey && isNoteKey (key));
    return true;
}

bool ControlsView::keyStateChanged (bool)
{
    if (learnedKeyStillDown != noKey && ! juce::KeyPress::isKeyCurrentlyDown (learnedKeyStillDown))
        learnedKeyStillDown = noKey;
    return false;
}

void ControlsView::noteLearned (int note)
{
    if (! learning.has_value() || learning->input != Input::pianoKey)
        return;
    const auto action = learning->action;
    finishLearning();
    const auto displaced = bindings.bindNote (action, note);
    bound (action, displaced, MapHelper::intToStringNote (note), false);
}

void ControlsView::bound (TriggerAction action, std::optional<TriggerAction> displaced, const juce::String& what, bool stopsPlayingNote)
{
    juce::StringArray parts;
    if (displaced.has_value())
        parts.add (what + Text::nowFires + TriggerActions::info (action).label
                   + Text::noLongerStart + TriggerActions::info (*displaced).label + Text::noLongerEnd);
    if (stopsPlayingNote)
        parts.add (what + Text::noLongerPlays);
    if (! parts.isEmpty() && onMessage)
        onMessage (parts.joinIntoString (juce::String::fromUTF8 (Text::andSeparatorUtf8)));

    if (onBindingsChanged)
        onBindingsChanged();
    repaint();
}

void ControlsView::clearBinding (TriggerAction action, Input input)
{
    cancelLearn();
    if (input == Input::pcKey)
        bindings.clearKey (action);
    else
        bindings.clearNote (action);
    if (onBindingsChanged)
        onBindingsChanged();
    repaint();
}

void ControlsView::resetToDefaults()
{
    cancelLearn();
    auto reset = [this, aliveToken = std::weak_ptr<bool> (alive)]
    {
        if (aliveToken.expired())
            return;
        bindings.resetPcToDefaults();
        bindings.clearPiano();
        if (onBindingsChanged)
            onBindingsChanged();
        repaint();
    };
    if (confirmReset)
        confirmReset (reset);
    else
        reset();
}

juce::String ControlsView::pcText (TriggerAction action) const
{
    if (learning.has_value() && learning->action == action && learning->input == Input::pcKey)
        return juce::String::fromUTF8 (Text::pressUtf8);
    const auto key = bindings.pcKey (action);
    return key.isValid() ? keyText (key) : juce::String::fromUTF8 (Text::emptyBoxUtf8);
}

juce::String ControlsView::pianoText (TriggerAction action) const
{
    if (learning.has_value() && learning->action == action && learning->input == Input::pianoKey)
        return juce::String::fromUTF8 (Text::playUtf8);
    const auto note = bindings.pianoNote (action);
    return note != TriggerBindings::noNote ? MapHelper::intToStringNote (note) : juce::String::fromUTF8 (Text::emptyBoxUtf8);
}

//==============================================================================
void ControlsView::visibilityChanged()
{
    if (! isVisible())
        cancelLearn();
}

void ControlsView::focusLost (juce::Component::FocusChangeType)
{
    cancelLearn();   // clicked elsewhere: stop learning
}

void ControlsView::mouseUp (const juce::MouseEvent& event)
{
    const auto position = event.position;
    for (const auto& row : layout.rows)
    {
        for (const auto input : { Input::pcKey, Input::pianoKey })
        {
            const auto box = input == Input::pcKey ? keycapBox (row) : noteBox (row);
            if (! box.contains (position))
                continue;
            if (event.mods.isPopupMenu())
                clearBinding (row.action, input);
            else
                beginLearn (row.action, input);
            return;
        }
    }
    cancelLearn();   // a click anywhere else stops learning
}

void ControlsView::resized()
{
    layout = ControlsLayout::compute (getLocalBounds(), scale);
    const auto width = resetButton.getExactWidth();
    resetButton.setBounds (juce::Rectangle<float> (static_cast<float> (layout.bottomRow.getRight()) - width,
                                                   static_cast<float> (layout.bottomRow.getY()), width,
                                                   static_cast<float> (layout.bottomRow.getHeight())).toNearestInt());
}

//==============================================================================
juce::Rectangle<float> ControlsView::keycapBox (const ControlsLayout::Row& row) const
{
    using namespace Board;
    const auto column = row.keycapColumn.toFloat();
    const auto width = juce::jlimit (keycapMinWidth * scale, column.getWidth(),
                                     textWidth (keycapFont (scale), pcText (row.action)) + keycapPadding * halves * scale);
    return column.withWidth (width);
}

juce::Rectangle<float> ControlsView::noteBox (const ControlsLayout::Row& row) const
{
    using namespace Board;
    const auto column = row.noteColumn.toFloat();
    const auto width = juce::jlimit (noteMinWidth * scale, column.getWidth(),
                                     textWidth (noteFont (scale), pianoText (row.action)) + notePadding * halves * scale);
    return column.withWidth (width);
}

void ControlsView::paint (juce::Graphics& g)
{
    using namespace Board;

    // The page's own gradient, as the frame paints it behind the General columns this view covers.
    const auto parentHeight = getParentComponent() != nullptr ? static_cast<float> (getParentHeight()) : static_cast<float> (getHeight());
    g.setGradientFill (juce::ColourGradient::vertical (StagePalette::pageTop, static_cast<float> (-getY()),
                                                       StagePalette::pageBottom, parentHeight - static_cast<float> (getY())));
    g.fillAll();

    const std::array<TriggerGroup, columnCount> groups { TriggerGroup::introVariation, TriggerGroup::fillBreakEnd,
                                                          TriggerGroup::transport, TriggerGroup::partsPages };
    for (size_t columnIndex {}; columnIndex < layout.columns.size(); ++columnIndex)
    {
        // Heading: the group's name and a rule to the column's end.
        const auto heading = layout.headings[columnIndex].toFloat();
        const auto title = groupTitle (groups[columnIndex]).toUpperCase();
        g.setFont (silk (scale));
        g.setColour (StagePalette::silkscreenText);
        g.drawText (title, heading, juce::Justification::centredLeft, false);
        const auto ruleLeft = heading.getX() + textWidth (silk (scale), title) + headingRuleGap * scale;
        g.setColour (StagePalette::ruleLine);
        g.fillRect (juce::Rectangle<float> (ruleLeft, heading.getCentreY(), heading.getRight() - ruleLeft, juce::jmax (scale, borderWidth)));

        // Column headers, over the name / keycap / note columns of the first row of the group.
        const auto header = layout.headers[columnIndex].toFloat();
        g.setFont (silkDim (scale));
        g.setColour (StagePalette::silkscreenDimText);
        for (const auto& row : layout.rows)
            if (static_cast<size_t> (TriggerActions::info (row.action).group) == columnIndex)
            {
                g.drawText (Text::actionHeader.toUpperCase(), header.withX (static_cast<float> (row.name.getX())), juce::Justification::centredLeft, false);
                g.drawText (Text::pcKeyHeader.toUpperCase(), header.withX (static_cast<float> (row.keycapColumn.getX())), juce::Justification::centredLeft, false);
                g.drawText (Text::pianoHeader.toUpperCase(), header.withX (static_cast<float> (row.noteColumn.getX())), juce::Justification::centredLeft, false);
                break;
            }
    }

    for (const auto& row : layout.rows)
        paintRow (g, row);

    // Bottom row: the hint, then a rule up to Reset to defaults.
    const auto bottom = layout.bottomRow.toFloat();
    const auto hint = juce::String::fromUTF8 (Text::hintUtf8).toUpperCase();
    const auto hintRoom = static_cast<float> (resetButton.getX()) - bottom.getX() - bottomRuleGap * scale;
    const auto hintWidth = juce::jmin (textWidth (silkDim (scale), hint), hintRoom);
    g.setFont (silkDim (scale));
    g.setColour (StagePalette::silkscreenDimText);
    g.drawText (hint, bottom.withWidth (hintWidth), juce::Justification::centredLeft, true);
    const auto ruleLeft = bottom.getX() + hintWidth + bottomRuleGap * scale;
    const auto ruleRight = static_cast<float> (resetButton.getX()) - bottomRuleGap * scale;
    if (ruleRight > ruleLeft)
    {
        g.setColour (StagePalette::ruleLine);
        g.fillRect (juce::Rectangle<float> (ruleLeft, bottom.getCentreY(), ruleRight - ruleLeft, juce::jmax (scale, borderWidth)));
    }
}

void ControlsView::paintRow (juce::Graphics& g, const ControlsLayout::Row& row) const
{
    using namespace Board;
    const auto box = row.box.toFloat();
    const auto lineHeight = juce::jmax (scale, borderWidth);
    g.setColour (StagePalette::controlsRowLine);
    g.fillRect (box.withHeight (lineHeight));
    const auto& groupRows = TriggerActions::all();
    const bool lastInGroup = std::none_of (groupRows.begin(), groupRows.end(), [&row] (const TriggerActionInfo& entry)
    {
        return entry.group == TriggerActions::info (row.action).group && entry.action > row.action;
    });
    if (lastInGroup)
        g.fillRect (box.withTop (box.getBottom()).withHeight (lineHeight));

    g.setFont (nameFont (scale));
    g.setColour (StagePalette::silkscreenText);
    g.drawText (TriggerActions::info (row.action).label.toUpperCase(), row.name.toFloat(), juce::Justification::centredLeft, false);

    // PC keycap.
    const auto cap = keycapBox (row);
    const auto radius = keycapRadius * scale;
    const auto capText = pcText (row.action);
    const bool capLearning = learning.has_value() && learning->action == row.action && learning->input == Input::pcKey;
    const bool capEmpty = ! capLearning && ! bindings.pcKey (row.action).isValid();
    if (capEmpty)
    {
        juce::Path outline;
        outline.addRoundedRectangle (cap.reduced (borderWidth * scale / halves), radius);
        const float dashes[] { dashLength * scale, dashLength * scale };
        juce::PathStrokeType (borderWidth * scale).createDashedStroke (outline, outline, dashes, static_cast<int> (std::size (dashes)));
        g.setColour (StagePalette::keycapEmptyBorder);
        g.fillPath (outline);
        g.setColour (StagePalette::keycapEmptyText);
    }
    else
    {
        if (capLearning)
        {
            juce::Path glow;
            glow.addRoundedRectangle (cap, radius);
            juce::DropShadow (StagePalette::learnGlow, juce::roundToInt (learnGlowRadius * scale), {}).drawForPath (g, glow);
        }
        else
        {
            g.setColour (StagePalette::keycapDropEdge);
            g.fillRoundedRectangle (cap.translated (float {}, keycapDrop * scale), radius);
        }
        g.setGradientFill (juce::ColourGradient::vertical (capLearning ? StagePalette::learnTop : StagePalette::keycapTop, cap.getY(),
                                                           capLearning ? StagePalette::learnBottom : StagePalette::keycapBottom, cap.getBottom()));
        g.fillRoundedRectangle (cap, radius);
        g.setColour (capLearning ? StagePalette::learnBorder : StagePalette::keycapBorder);
        g.drawRoundedRectangle (cap.reduced (borderWidth * scale / halves), radius, borderWidth * scale);
        if (! capLearning)
        {
            g.setColour (StagePalette::keycapHighlight);
            g.fillRect (cap.reduced (radius, borderWidth * scale).withHeight (borderWidth * scale));
        }
        g.setColour (capLearning ? StagePalette::learnText : StagePalette::keycapText);
    }
    g.setFont (keycapFont (scale));
    g.drawText (capText.toUpperCase(), cap, juce::Justification::centred, false);   // .keycap: text-transform uppercase

    // Piano note box (LCD); dimmed when the PC keyboard plays.
    const auto note = noteBox (row);
    const bool noteLearning = learning.has_value() && learning->action == row.action && learning->input == Input::pianoKey;
    const bool noteEmpty = ! noteLearning && bindings.pianoNote (row.action) == TriggerBindings::noNote;
    if (keyboard.isEmpty())
        g.beginTransparencyLayer (dimmedPianoAlpha);
    if (noteLearning)
    {
        g.setGradientFill (juce::ColourGradient::vertical (StagePalette::learnTop, note.getY(), StagePalette::learnBottom, note.getBottom()));
        g.fillRoundedRectangle (note, noteRadius * scale);
        g.setColour (StagePalette::learnText);
    }
    else
    {
        g.setColour (noteEmpty ? StagePalette::noteEmpty : StagePalette::lcd);
        g.fillRoundedRectangle (note, noteRadius * scale);
        g.setColour (noteEmpty ? StagePalette::noteEmptyText : StagePalette::lcdInk);
    }
    g.setFont (noteFont (scale));
    g.drawText (pianoText (row.action), note, juce::Justification::centred, false);
    if (keyboard.isEmpty())
        g.endTransparencyLayer();
}
