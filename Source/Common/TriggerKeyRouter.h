#pragma once

#include "TriggerBindings.h"
#include <algorithm>
#include <functional>
#include <vector>

/** Turns PC key presses into trigger actions (spec 2026-12-01-assignable-triggers): once per press - the key's
    auto-repeat fires nothing until it is let go - and never while a text field has the keyboard focus (typing a
    search must not start the style). Reads the live bindings it is given; no UI, no device. */
class TriggerKeyRouter
{
public:
    explicit TriggerKeyRouter (const TriggerBindings& liveBindings) : bindings (liveBindings) {}

    /** A key went down (JUCE's keyPressed, auto-repeat included). Returns the action to fire, at most once per press. */
    std::optional<TriggerAction> keyDown (const juce::KeyPress& key, bool textFieldHasFocus)
    {
        if (textFieldHasFocus)
            return {};

        const auto action = bindings.actionForKey (key);
        if (! action.has_value())
            return {};

        if (std::find (heldKeyCodes.begin(), heldKeyCodes.end(), key.getKeyCode()) != heldKeyCodes.end())
            return {};   // the same press repeating

        heldKeyCodes.push_back (key.getKeyCode());
        return action;
    }

    /** JUCE's keyStateChanged: forgets the keys no longer held, so their next press fires again. */
    void keysChanged (const std::function<bool (int keyCode)>& isKeyDown)
    {
        heldKeyCodes.erase (std::remove_if (heldKeyCodes.begin(), heldKeyCodes.end(),
                                            [&isKeyDown] (int keyCode) { return ! isKeyDown (keyCode); }),
                            heldKeyCodes.end());
    }

    bool isBound (const juce::KeyPress& key) const { return bindings.actionForKey (key).has_value(); }

    /** The app lost the keyboard focus: releases there never arrive, so no key counts as held any more. */
    void forgetHeldKeys() { heldKeyCodes.clear(); }

private:
    const TriggerBindings& bindings;
    std::vector<int> heldKeyCodes;
};
