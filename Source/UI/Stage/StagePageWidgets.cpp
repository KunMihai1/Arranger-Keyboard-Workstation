#include "StagePageWidgets.h"
#include <cmath>
#include "StageFonts.h"
#include "StageWidgets.h"
#include "../../Common/AppColours.h"

namespace
{
    constexpr bool  semiBold        = true;
    constexpr bool  medium          = false;
    constexpr float halves          = 2.0f;
    constexpr float disabledAlpha   = 0.4f;
    constexpr float silkBrightSpacing = 0.12f;   // .silk letter-spacing
    constexpr float wholeAlpha      = 1.0f;      // the shadow's alpha, shared out over its stops
    constexpr double faderLowest    = 0.0;
    constexpr double faderHighest   = 127.0;     // MIDI CC7
    constexpr double faderStep      = 1.0;
    // .fader-cap gradient stops: #5b5c60 0, #3a3b3e 45 %, #1c1d1f 50 %, #3a3b3e 55 %, #2c2d30 100 %
    constexpr double capMidStop     = 0.45;
    constexpr double capGrooveStop  = 0.5;
    constexpr double capLowStop     = 0.55;
    constexpr int    capShadowStops = 4;
    constexpr int    firstShadowStep = 1;
}

//==============================================================================
SegButton::SegButton (const juce::String& text, Style buttonStyle, bool withLed, RubberButton::LedColour withLedColour)
    : juce::Button (text),
      style (buttonStyle),
      hasLed (withLed),
      ledColour (withLedColour),
      boardHeight (buttonStyle == Style::instrument ? StageMetrics::instrumentHeight : StageMetrics::segHeight)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);   // owner: every button shows the hand
}

void SegButton::setLedOn (bool shouldBeOn)
{
    if (ledOn != shouldBeOn)
    {
        ledOn = shouldBeOn;
        repaint();
    }
}

bool SegButton::isLedOn() const { return ledOn; }
SegButton::Style SegButton::getStyle() const { return style; }

void SegButton::setScale (float newScale)
{
    scale = newScale;
    repaint();
}

void SegButton::setBoardHeight (int newBoardHeight)
{
    boardHeight = newBoardHeight;
    repaint();
}

void SegButton::setTextSize (float newCssPixelSize)
{
    textSize = newCssPixelSize;
    repaint();
}

void SegButton::setPaddingSide (int newBoardPadding)
{
    paddingSide = newBoardPadding;
    repaint();
}

float SegButton::scaled (float referenceLength) const { return referenceLength * scale; }
float SegButton::scaled (int referenceLength) const   { return static_cast<float> (referenceLength) * scale; }

juce::Font SegButton::labelFont() const
{
    const auto spacing = style == Style::instrument ? StageMetrics::instrumentSpacing : StageMetrics::segLabelSpacing;
    return StageFonts::silkscreen (scaled (textSize), semiBold, spacing);
}

juce::String SegButton::shownText() const
{
    // .seg is text-transform: uppercase; the instrument button shows the name as it is.
    return style == Style::instrument ? getButtonText() : getButtonText().toUpperCase();
}

int SegButton::getPreferredWidth() const
{
    return juce::roundToInt (getExactWidth());
}

float SegButton::getExactWidth() const
{
    using namespace StageMetrics;
    if (style == Style::instrument)
        return scaled (instrumentWidth);

    auto width = juce::GlyphArrangement::getStringWidth (labelFont(), shownText()) + scaled (paddingSide + segBorder) * halves;
    if (hasLed)
        width += scaled (ledDiameter + segLedGap);
    return width;
}

int SegButton::getPreferredHeight() const
{
    return juce::roundToInt (scaled (boardHeight));
}

juce::Rectangle<float> SegButton::getLedBounds() const
{
    using namespace StageMetrics;
    const auto diameter = scaled (ledDiameter);
    const auto face     = getLocalBounds().toFloat().withHeight (scaled (boardHeight));
    return { face.getX() + scaled (segBorder + paddingSide), face.getCentreY() - diameter / halves, diameter, diameter };
}

void SegButton::paintButton (juce::Graphics& g, bool isHighlighted, bool isDown)
{
    juce::ignoreUnused (isHighlighted);
    using namespace StageMetrics;

    const bool lit    = style == Style::lit;
    const auto border = scaled (segBorder);
    auto face = getLocalBounds().toFloat().withHeight (juce::jmin (scaled (boardHeight), static_cast<float> (getHeight())));

    const auto top    = lit ? StagePalette::litTop : StagePalette::rubberTop;
    const auto bottom = lit ? StagePalette::litBottom : StagePalette::rubberBottom;

    if (style == Style::instrument)
    {
        // .inst: rounded, with a 2 px drop edge under it (box-shadow 0 2px 0 #0d0e0f); pressed, it sits down on it.
        const auto corner = scaled (instrumentCorner);
        const auto drop   = scaled (instrumentDropEdge);
        if (isDown)
            face.translate (float {}, drop / halves);
        g.setColour (StagePalette::rubberDropEdge);
        g.fillRoundedRectangle (face.translated (float {}, isDown ? drop / halves : drop), corner);
        g.setGradientFill (juce::ColourGradient::vertical (top, face.getY(), bottom, face.getBottom()));
        g.fillRoundedRectangle (face, corner);
        g.setColour (StagePalette::rubberBorder);
        g.drawRoundedRectangle (face.reduced (border / halves), corner, border);
    }
    else
    {
        // .seg: square, flat gradient, 1 px border; pressed = the lower half's colour all over.
        if (isDown)
            g.setColour (bottom);
        else
            g.setGradientFill (juce::ColourGradient::vertical (top, face.getY(), bottom, face.getBottom()));
        g.fillRect (face);
        g.setColour (lit ? StagePalette::litBorder : StagePalette::rubberBorder);
        g.drawRect (face, border);
    }

    if (hasLed)
        StageDrawing::drawLed (g, getLedBounds(), ledOn,
                               ledColour == RubberButton::LedColour::green ? StagePalette::ledGreen : StagePalette::ledRed, scale);

    auto colour = lit ? StagePalette::litText : StagePalette::silkscreenText;
    if (! isEnabled())
        colour = colour.withAlpha (disabledAlpha);
    g.setColour (colour);
    g.setFont (labelFont());

    if (style == Style::instrument)
    {
        // .inst: centred, cut with an ellipsis inside its padding.
        g.drawText (shownText(), face.reduced (scaled (instrumentPadding), float {}), juce::Justification::centred, true);
        return;
    }

    // .seg: without an LED the text is centred, so a button at its own width (equal padding both sides) and one
    // stretched to share a row (New / Edit / Load / Del, the full-width "Open folder") both look right. With an
    // LED it starts after the LED, centred in what is left once the button is clearly wider than its text.
    // The area runs to the border, so rounding never drops the last letter.
    const auto textStart = scaled (segBorder + paddingSide) + (hasLed ? scaled (ledDiameter + segLedGap) : float {});
    auto textArea = face.reduced (scaled (segBorder), float {});
    bool centred = ! hasLed;
    if (hasLed)
    {
        centred = getWidth() > getPreferredWidth() + juce::roundToInt (scaled (segPaddingSide));
        textArea = centred ? textArea.withTrimmedLeft (textStart - scaled (segBorder))
                           : face.withTrimmedLeft (textStart).withTrimmedRight (scaled (segBorder));
    }
    g.drawText (shownText(), textArea, centred ? juce::Justification::centred : juce::Justification::centredLeft, false);
}

//==============================================================================
SilkLabel::SilkLabel (const juce::String& labelText, Tone labelTone)
    : text (labelText),
      tone (labelTone),
      letterSpacing (labelTone == Tone::bright ? silkBrightSpacing : StageMetrics::silkDimSpacing)
{
    setInterceptsMouseClicks (false, false);
}

void SilkLabel::setText (const juce::String& newText)
{
    if (text != newText)
    {
        text = newText;
        repaint();
    }
}

juce::String SilkLabel::getText() const { return text; }

void SilkLabel::setScale (float newScale)
{
    scale = newScale;
    repaint();
}

void SilkLabel::setTextStyle (float newCssPixelSize, float newLetterSpacingEm)
{
    textSize      = newCssPixelSize;
    letterSpacing = newLetterSpacingEm;
    repaint();
}

juce::Font SilkLabel::font() const
{
    return StageFonts::silkscreen (textSize * scale, tone == Tone::bright ? semiBold : medium, letterSpacing);
}

int SilkLabel::getPreferredWidth() const
{
    return juce::roundToInt (std::ceil (getExactWidth()));
}

float SilkLabel::getExactWidth() const
{
    return juce::GlyphArrangement::getStringWidth (font(), text.toUpperCase());
}

void SilkLabel::paint (juce::Graphics& g)
{
    g.setColour (tone == Tone::bright ? StagePalette::silkscreenText : StagePalette::silkscreenDimText);
    // Not drawText: it drops a last letter that overruns the box, and a page frame rounding the label's
    // exact width down to whole pixels made that happen ("INSTRUMEN", "SOR"). The overrun is only the
    // trailing letter-spacing, so every glyph is laid out and the box merely centres the line.
    juce::GlyphArrangement line;
    line.addLineOfText (font(), text.toUpperCase(), float {}, float {});
    const auto bounds = getLocalBounds().toFloat();
    line.justifyGlyphs (int {}, line.getNumGlyphs(), bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight(),
                        juce::Justification::centredLeft);
    line.draw (g);
}

//==============================================================================
namespace
{
    constexpr float   arrowWidthRatio  = 0.45f;   // a field arrow: a small triangle in its half of the arrow area
    constexpr float   arrowHeightRatio = 0.25f;
    constexpr int     oneStep         = 1;
}

StageField::StageField()
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    // The choice is painted here (paint); the ComboBox's own label only serves the list.
    setColour (juce::ComboBox::textColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::arrowColourId, juce::Colours::transparentBlack);
}

void StageField::setScale (float newScale)
{
    scale = newScale;
    repaint();
}

void StageField::step (bool forward)
{
    const auto next = juce::jlimit (int {}, juce::jmax (int {}, getNumItems() - oneStep),
                                    getSelectedItemIndex() + (forward ? oneStep : -oneStep));
    if (next != getSelectedItemIndex())
        setSelectedItemIndex (next, juce::sendNotificationSync);
}

juce::Rectangle<float> StageField::getRightArrowBounds() const
{
    const auto arrows = getLocalBounds().toFloat().withTrimmedRight (static_cast<float> (StageMetrics::fieldPadding) * scale)
                            .removeFromRight (static_cast<float> (StageMetrics::fieldArrowWidth) * scale);
    return arrows.withTrimmedLeft (arrows.getWidth() / halves);
}

juce::Rectangle<float> StageField::getLeftArrowBounds() const
{
    const auto right = getRightArrowBounds();
    return right.withX (right.getX() - right.getWidth());
}

void StageField::paint (juce::Graphics& g)
{
    using namespace StageMetrics;
    const auto bounds = getLocalBounds().toFloat();
    const auto corner = static_cast<float> (fieldCorner) * scale;
    g.setColour (StagePalette::lcd);
    g.fillRoundedRectangle (bounds, corner);
    g.setGradientFill (juce::ColourGradient::vertical (StagePalette::lcdInset, bounds.getY(), juce::Colours::transparentBlack,
                                                       bounds.getY() + static_cast<float> (lcdInsetShadow) * scale));
    g.fillRoundedRectangle (bounds.withHeight (static_cast<float> (lcdInsetShadow) * scale), corner);

    auto colour = StagePalette::lcdInk;
    if (! isEnabled())
        colour = colour.withAlpha (disabledAlpha);
    g.setColour (colour);
    g.setFont (StageFonts::lcd (fieldTextSize * scale));
    const auto padding = static_cast<float> (fieldPadding) * scale;
    const auto arrows  = getLeftArrowBounds().getUnion (getRightArrowBounds());
    g.drawText (getText(), bounds.withTrimmedLeft (padding).withRight (arrows.getX()), juce::Justification::centredLeft, true);
    // The board's two small arrows, drawn (the LCD font has no right-pointing small triangle).
    for (const bool right : { false, true })
    {
        const auto box = right ? getRightArrowBounds() : getLeftArrowBounds();
        const auto width = box.getWidth() * arrowWidthRatio;
        const auto height = bounds.getHeight() * arrowHeightRatio;
        const auto centre = box.getCentre();
        juce::Path arrow;
        if (right)
            arrow.addTriangle (centre.x - width / halves, centre.y - height / halves, centre.x - width / halves, centre.y + height / halves,
                               centre.x + width / halves, centre.y);
        else
            arrow.addTriangle (centre.x + width / halves, centre.y - height / halves, centre.x + width / halves, centre.y + height / halves,
                               centre.x - width / halves, centre.y);
        g.fillPath (arrow);
    }
}

void StageField::mouseDown (const juce::MouseEvent& event)
{
    if (! isEnabled())
        return;
    if (getLeftArrowBounds().contains (event.position))
        step (false);
    else if (getRightArrowBounds().contains (event.position))
        step (true);
    else
        juce::ComboBox::mouseDown (event);   // the list
}

//==============================================================================
RowToggle::RowToggle (const juce::String& text, Kind rowKind)
    : juce::Button (text), kind (rowKind)
{
    setClickingTogglesState (kind == Kind::setting);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void RowToggle::setScale (float newScale)
{
    scale = newScale;
    repaint();
}

bool RowToggle::isLedOn() const
{
    return kind == Kind::setting && getToggleState();
}

juce::Rectangle<float> RowToggle::getLedBounds() const
{
    const auto diameter = static_cast<float> (StageMetrics::ledDiameter) * scale;
    return { static_cast<float> (glowRoom()), static_cast<float> (getHeight()) / halves - diameter / halves, diameter, diameter };
}

int RowToggle::glowRoom() const
{
    return static_cast<int> (std::ceil (static_cast<float> (StageMetrics::ledGlowRadius) * scale));
}

juce::Rectangle<int> RowToggle::boundsForBoardBox (juce::Rectangle<int> boardBox) const
{
    return boardBox.withLeft (boardBox.getX() - glowRoom());
}

void RowToggle::paintButton (juce::Graphics& g, bool, bool)
{
    using namespace StageMetrics;
    StageDrawing::drawLed (g, getLedBounds(), isLedOn(), StagePalette::ledRed, scale);
    auto colour = StagePalette::silkscreenText;
    if (! isEnabled())
        colour = colour.withAlpha (disabledAlpha);
    g.setColour (colour);
    g.setFont (StageFonts::silkscreen (silkLabelSize * scale, semiBold, rowToggleSpacing));
    const auto textLeft = static_cast<float> (glowRoom()) + static_cast<float> (ledDiameter + rowToggleGap) * scale;
    g.drawText (getButtonText().toUpperCase(), getLocalBounds().toFloat().withTrimmedLeft (textLeft), juce::Justification::centredLeft, false);
}

//==============================================================================
TitleDivider::TitleDivider()
{
    setInterceptsMouseClicks (false, false);
}

void TitleDivider::paint (juce::Graphics& g)
{
    // The owner sizes it: the rule's width (1 board px, scaled) by the divider's height.
    g.setColour (StagePalette::ruleLine);
    g.fillRect (getLocalBounds());
}

//==============================================================================
StageFader::StageFader()
{
    setSliderStyle (juce::Slider::LinearVertical);
    setTextBoxStyle (juce::Slider::NoTextBox, false, {}, {});
    setRange (faderLowest, faderHighest, faderStep);
    setSliderSnapsToMousePosition (false);   // a real fader moves by the drag, it never jumps to the click
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void StageFader::setScale (float newScale)
{
    scale = newScale;
    repaint();
}

float StageFader::scaled (float referenceLength) const { return referenceLength * scale; }
float StageFader::scaled (int referenceLength) const   { return static_cast<float> (referenceLength) * scale; }

void StageFader::mouseDown (const juce::MouseEvent& event)
{
    valueAtGrab = getValue();
    juce::Slider::mouseDown (event);
}

void StageFader::mouseDrag (const juce::MouseEvent& event)
{
    if (! isEnabled())
        return;
    const auto travel = scaled (StageMetrics::faderCapTravel);
    const auto moved  = -static_cast<double> (event.getDistanceFromDragStartY()) / static_cast<double> (travel);
    setValue (valueAtGrab + moved * (getMaximum() - getMinimum()), juce::sendNotificationSync);
}

float StageFader::capTopFor (double value)
{
    const auto travel = static_cast<double> (StageMetrics::faderCapTravel);
    return static_cast<float> (travel - travel * value / faderHighest);
}

void StageFader::paint (juce::Graphics& g)
{
    using namespace StageMetrics;
    // The board's 40 x 132 fader, centred in the component.
    const auto box = getLocalBounds().toFloat().withSizeKeepingCentre (scaled (faderWidth), scaled (faderHeight));

    g.setColour (StagePalette::faderScale);
    for (int mark {}; mark < faderScaleMarks; ++mark)
        g.fillRect (box.getX() + scaled (faderScaleLeft), box.getY() + scaled (faderSlotTop + mark * faderScaleStep),
                    scaled (faderScaleWidth), scaled (ruleWidth));

    const juce::Rectangle<float> slot { box.getX() + scaled (faderSlotLeft), box.getY() + scaled (faderSlotTop),
                                        scaled (faderSlotWidth), scaled (faderSlotHeight) };
    const auto slotCorner = scaled (faderSlotCorner);
    g.setColour (StagePalette::faderSlotShine);
    g.fillRoundedRectangle (slot.translated (float {}, scaled (ruleWidth)), slotCorner);
    g.setColour (StagePalette::faderSlot);
    g.fillRoundedRectangle (slot, slotCorner);
    g.setGradientFill (juce::ColourGradient::vertical (StagePalette::faderSlotShade, slot.getY(),
                                                       juce::Colours::transparentBlack, slot.getY() + scaled (ruleWidth)));
    g.fillRoundedRectangle (slot, slotCorner);

    const juce::Rectangle<float> cap { box.getX() + scaled (faderCapLeft), box.getY() + capTopFor (getValue()) * scale,
                                       scaled (faderCapWidth), scaled (faderCapHeight) };
    const auto capCorner = scaled (faderCapCorner);

    // box-shadow 0 3px 4px rgba(0,0,0,.6): a soft shadow under the cap, fading over the blur.
    const auto blur = scaled (faderCapShadowBlur);
    for (int step = firstShadowStep; step <= capShadowStops; ++step)
    {
        const auto spread = blur * static_cast<float> (step) / static_cast<float> (capShadowStops);
        g.setColour (StagePalette::faderCapShadow.withMultipliedAlpha (wholeAlpha / static_cast<float> (capShadowStops)));
        g.fillRoundedRectangle (cap.translated (float {}, scaled (faderCapShadowY)).expanded (spread / halves), capCorner + spread / halves);
    }

    juce::ColourGradient body (StagePalette::faderCapTop, cap.getX(), cap.getY(), StagePalette::faderCapBottom, cap.getX(), cap.getBottom(), false);
    body.addColour (capMidStop,    StagePalette::faderCapMid);
    body.addColour (capGrooveStop, StagePalette::faderCapGroove);
    body.addColour (capLowStop,    StagePalette::faderCapMid);
    g.setGradientFill (body);
    g.fillRoundedRectangle (cap, capCorner);
    g.setColour (StagePalette::faderCapShine);
    g.fillRect (cap.reduced (capCorner, float {}).withHeight (scaled (ruleWidth)));
}

//==============================================================================
namespace
{
    constexpr float lcdInputSelectionAlpha = 0.3f;
}

StageLcdInput::StageLcdInput (const juce::String& hintText) : hint (hintText)
{
    // The LCD is painted here (paint / paintOverChildren); the editor only draws its text and caret.
    setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TextEditor::textColourId, StagePalette::lcdInputInk);
    setColour (juce::TextEditor::highlightColourId, StagePalette::lcdInk.withAlpha (lcdInputSelectionAlpha));
    setColour (juce::TextEditor::highlightedTextColourId, StagePalette::lcdInk);
    setColour (juce::CaretComponent::caretColourId, StagePalette::lcdInk);
    setMultiLine (false);
    setJustification (juce::Justification::centredLeft);
    setScale (scale);
}

void StageLcdInput::setScale (float newScale)
{
    scale = newScale;
    const auto font = StageFonts::lcd (StageMetrics::fieldTextSize * scale);
    setFont (font);
    applyFontToAllText (font);
    setTextToShowWhenEmpty (hint, StagePalette::lcdInputInk);
    setIndents (juce::roundToInt (static_cast<float> (StageMetrics::fieldPadding) * scale), int {});
    repaint();
}

void StageLcdInput::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (StagePalette::lcd);
    g.fillRoundedRectangle (bounds, static_cast<float> (StageMetrics::fieldCorner) * scale);
}

void StageLcdInput::paintOverChildren (juce::Graphics& g)
{
    juce::TextEditor::paintOverChildren (g);   // the hint while empty
    // inset 0 1px 2px rgba(0,0,0,.45), as the fields
    const auto bounds = getLocalBounds().toFloat();
    const auto shade = static_cast<float> (StageMetrics::lcdInsetShadow) * scale;
    g.setGradientFill (juce::ColourGradient::vertical (StagePalette::lcdInset, bounds.getY(), juce::Colours::transparentBlack,
                                                       bounds.getY() + shade));
    g.fillRoundedRectangle (bounds.withHeight (shade), static_cast<float> (StageMetrics::fieldCorner) * scale);
}

//==============================================================================
namespace StageLcd
{
    juce::Colour textColour (bool selected)
    {
        return selected ? StagePalette::lcd : StagePalette::lcdInk;
    }

    juce::Font rowFont (float scale)
    {
        return StageFonts::lcd (StageMetrics::lcdListTextSize * scale);
    }

    void paintPanel (juce::Graphics& g, juce::Rectangle<float> area, float scale)
    {
        const auto corner = static_cast<float> (StageMetrics::lcdListCorner) * scale;
        g.setColour (StagePalette::lcd);
        g.fillRoundedRectangle (area, corner);
        // inset 0 1px 3px rgba(0,0,0,.5): darkest at the top edge, gone a few px in.
        const auto shade = static_cast<float> (StageMetrics::lcdInsetShadow + StageMetrics::ruleWidth) * scale;
        g.setGradientFill (juce::ColourGradient::vertical (StagePalette::lcdInset, area.getY(),
                                                           juce::Colours::transparentBlack, area.getY() + shade));
        g.fillRoundedRectangle (area.withHeight (shade), corner);
    }

    juce::Rectangle<float> rowLeftTextArea (juce::Rectangle<int> row, float scale, const juce::String& rightText)
    {
        auto text = row.toFloat().reduced (static_cast<float> (StageMetrics::lcdRowPaddingSide) * scale, float {});
        if (rightText.isNotEmpty())
            text.removeFromRight (juce::GlyphArrangement::getStringWidth (rowFont (scale), rightText)
                                  + static_cast<float> (StageMetrics::lcdRowTextGap) * scale);
        return text;
    }

    juce::Colour alertColour (bool selected)
    {
        return selected ? StagePalette::lcdAlertLit : StagePalette::lcdAlertInk;
    }

    void paintRow (juce::Graphics& g, juce::Rectangle<int> row, float scale,
                   const juce::String& leftText, const juce::String& rightText, bool selected)
    {
        paintRow (g, row, scale, leftText, rightText, selected, textColour (selected));
    }

    void paintRow (juce::Graphics& g, juce::Rectangle<int> row, float scale,
                   const juce::String& leftText, const juce::String& rightText, bool selected, juce::Colour ink)
    {
        g.setColour (selected ? StagePalette::lcdInk : StagePalette::lcd);
        g.fillRect (row);

        const auto text = row.toFloat().reduced (static_cast<float> (StageMetrics::lcdRowPaddingSide) * scale, float {});
        g.setColour (ink);
        g.setFont (rowFont (scale));
        g.drawText (leftText, rowLeftTextArea (row, scale, rightText), juce::Justification::centredLeft, true);
        if (rightText.isNotEmpty())
            g.drawText (rightText, text, juce::Justification::centredRight, false);
    }

    juce::Rectangle<float> headingRule (juce::Rectangle<float> area, float scale,
                                        const juce::String& title, const juce::String& dimText)
    {
        const auto gap   = static_cast<float> (StageMetrics::headingGap) * scale;
        const auto left  = area.getX() + juce::GlyphArrangement::getStringWidth (StageFonts::silkscreen (StageMetrics::silkLabelSize * scale, semiBold, silkBrightSpacing), title.toUpperCase()) + gap;
        auto right = area.getRight();
        if (dimText.isNotEmpty())
            right -= juce::GlyphArrangement::getStringWidth (StageFonts::silkscreen (StageMetrics::silkLabelSize * scale, medium, StageMetrics::silkDimSpacing), dimText.toUpperCase()) + gap;
        const auto thickness = static_cast<float> (StageMetrics::ruleWidth) * scale;
        return { left, area.getCentreY() - thickness / halves, juce::jmax (float {}, right - left), thickness };
    }

    void paintHeading (juce::Graphics& g, juce::Rectangle<float> area, float scale,
                       const juce::String& title, const juce::String& dimText)
    {
        g.setColour (StagePalette::silkscreenText);
        g.setFont (StageFonts::silkscreen (StageMetrics::silkLabelSize * scale, semiBold, silkBrightSpacing));
        g.drawText (title.toUpperCase(), area, juce::Justification::centredLeft, false);

        g.setColour (StagePalette::ruleLine);
        g.fillRect (headingRule (area, scale, title, dimText));

        if (dimText.isNotEmpty())
        {
            g.setColour (StagePalette::silkscreenDimText);
            g.setFont (StageFonts::silkscreen (StageMetrics::silkLabelSize * scale, medium, StageMetrics::silkDimSpacing));
            g.drawText (dimText.toUpperCase(), area, juce::Justification::centredRight, false);
        }
    }
}

//==============================================================================
namespace
{
    // Board PageLogin .link: 11 px SemiBold, .06em, amber, underlined.
    constexpr float linkTextSize       = 11.0f;
    constexpr float linkSpacing        = 0.06f;
    constexpr float linkUnderline      = 1.0f;
    constexpr float linkUnderlineDrop  = 1.5f;   // below the baseline
    constexpr float linkPressedAlpha   = 0.7f;
    constexpr bool  linkSemiBold       = true;
}

StageTextLink::StageTextLink (const juce::String& text) : juce::Button (text)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void StageTextLink::setScale (float newScale)
{
    scale = newScale;
    repaint();
}

juce::Font StageTextLink::font() const
{
    return StageFonts::silkscreen (linkTextSize * scale, linkSemiBold, linkSpacing);
}

float StageTextLink::getExactWidth() const
{
    return juce::GlyphArrangement::getStringWidth (font(), getButtonText());
}

void StageTextLink::paintButton (juce::Graphics& g, bool, bool isDown)
{
    const auto colour = isDown ? StagePalette::linkText.withMultipliedAlpha (linkPressedAlpha) : StagePalette::linkText;
    g.setColour (colour);
    juce::GlyphArrangement line;
    line.addLineOfText (font(), getButtonText(), float {}, float {});
    const auto bounds = getLocalBounds().toFloat();
    line.justifyGlyphs (int {}, line.getNumGlyphs(), bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight(),
                        juce::Justification::centredLeft);
    line.draw (g);

    if (line.getNumGlyphs() == int {})
        return;
    const auto& first = line.getGlyph (int {});
    g.fillRect (first.getLeft(), first.getBaselineY() + linkUnderlineDrop * scale, getExactWidth(), linkUnderline * scale);
}
