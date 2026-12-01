#include "MidiHandler.h"
#include "InstrumentHandler.h"
#include "MidiDevicesDB.h"

namespace MidiHandlerValues
{
	constexpr float silentVelocity = 0.0f;
	constexpr float fullVelocity   = 1.0f;
	constexpr int pitchWheelCentre = 0x2000;   // no bend
	constexpr int presetSettleMs   = 5;
}

/** Note span of each known keyboard size (lowest and highest MIDI note it sends). */
namespace KeyboardSizes
{
	struct KeyboardSpan { int keyCount; int lowestNote; int highestNote; };
	constexpr KeyboardSpan spans[] = {
		{ 25, 36, 60 },
		{ 49, 40, 88 },
		{ 61, 36, 96 },
		{ 88, 21, 108 },
	};
}

namespace InternalSynthQueue
{
	constexpr int queuedAtBlockStart = 0;   // every queued message plays at the start of the next block
	constexpr int noTimeShift = 0;
}

MidiHandler::MidiHandler(MidiDevice& device, InstrumentHandler* instrumentH) : midiDevice{ device }, instrumentHandler{instrumentH}
{
	for (auto& boundAction : triggerActionForNote)   // std::atomic starts unset: no note is a trigger
		boundAction.store(TriggerBindings::noAction, std::memory_order_relaxed);
}

MidiHandler::~MidiHandler()
{
}

void MidiHandler::setTriggerNotes(const TriggerBindings::NoteTable& table)
{
	for (size_t noteIndex {}; noteIndex < table.size(); ++noteIndex)
		triggerActionForNote[noteIndex].store(table[noteIndex], std::memory_order_relaxed);
}

void MidiHandler::beginNoteLearn(std::function<void(int note)> onNoteLearned)
{
	const juce::ScopedLock lock(midiMutex);
	noteLearnCallback = std::move(onNoteLearned);
}

void MidiHandler::cancelNoteLearn()
{
	const juce::ScopedLock lock(midiMutex);
	noteLearnCallback = nullptr;
}

bool MidiHandler::takeTriggerNote(int note)
{
	if (noteLearnCallback != nullptr)
	{
		auto learned = std::move(noteLearnCallback);   // once: the next note plays again
		noteLearnCallback = nullptr;
		learned(note);
		return true;
	}

	if (! juce::isPositiveAndBelow(note, TriggerBindings::midiNoteCount))
		return false;

	const int actionIndex = triggerActionForNote[static_cast<size_t>(note)].load(std::memory_order_relaxed);
	if (actionIndex == TriggerBindings::noAction)
		return false;

	if (onTriggerNote)
		onTriggerNote(actionIndex);
	return true;
}

void MidiHandler::handleIncomingMidiMessage(juce::MidiInput* source, const juce::MidiMessage& message)
{
	const juce::ScopedLock lock(midiMutex);

	// A piano trigger, or a note the Controls page is learning: it fires / is taken instead of playing.
	if (message.isNoteOn() && takeTriggerNote(message.getNoteNumber()))
		return;

	juce::MidiMessage processedMessage = message;

	if (message.isNoteOn())
	{
		int note = message.getNoteNumber();

		const int channel = channelForHand(note);
		int transposedNote = juce::jlimit(MidiFacts::lowestNote, MidiFacts::highestNote, note + transposeValue);

		if (note != this->startNoteSetting && note != this->endNoteSetting)
			feedChordNote(note, true);

		// Korg-style chord-zone mute: recognition above still runs, but we don't SOUND this onset when
		// muting. Only note-ONs are gated -- note-offs always pass, so a note can never get stuck.
		const bool muteChordZone = muteChordZoneNote(note);

		float velocity = message.getFloatVelocity();

		float volume = this->midiDevice.getVolume(message.getChannel());
		//DBG("VOLUME="+ juce::String(volume));
		float scaledVelocity = juce::jlimit(MidiHandlerValues::silentVelocity, MidiHandlerValues::fullVelocity, velocity * volume);

		juce::uint8 velocityByte = juce::MidiMessage::floatValueToMidiByte(scaledVelocity);

		bool isPlayable = false;

		// Decide playability from the note range FIRST -- independent of any external MIDI-OUT device.
		// (The internal SFZ works with no MIDI-OUT open; gating this on the device lock is what made
		//  a physical keyboard show/sound nothing on internal SFZ. Mirrors noteOnKeyboard.)
		if (note != this->startNoteSetting && note != this->endNoteSetting)
		{
			isPlayable = true;
		}
		else if (note == this->startNoteSetting)
		{
			if (onStartNoteSetting)
				onStartNoteSetting();
		}
		else if (note == this->endNoteSetting)
		{
			if (onEndNoteSetting)
				onEndNoteSetting();
		}

		// External MIDI-OUT is optional: only forward when a device is actually open.
		if (auto midiOut = midiDevice.getDeviceOUT().lock())
		{
			if (isPlayable)
			{
				//midiOut->sendMessageNow(juce::MidiMessage::noteOn(2, note+9, velocityByte));
				midiOut->sendMessageNow(juce::MidiMessage::pitchWheel(channel, MidiHandlerValues::pitchWheelCentre));
				if (! muteChordZone)
					midiOut->sendMessageNow(juce::MidiMessage::noteOn(channel, transposedNote, velocityByte));
				//midiOut->sendMessageNow(juce::MidiMessage::noteOn(2, note+10, velocityByte));
			}
		}

		if (isPlayable)
		{
			listeners.call(&MidiHandlerListener::noteOnReceived, note);
			//listeners.call(&MidiHandlerListener::handleIncomingMessage, juce::MidiMessage::controllerEvent(1, 91, 80));
			//listeners.call(&MidiHandlerListener::handleIncomingMessage, juce::MidiMessage::controllerEvent(1, 74, 100));
			if (! muteChordZone)
			{
				listeners.call(&MidiHandlerListener::handleIncomingMessage, juce::MidiMessage::noteOn(channel, note, velocityByte));

				// Feed the internal SFZ synth on the hand-split channel (transposed), matching noteOnKeyboard.
				// midiMutex is already held for this whole function, so add directly (no re-lock).
				queueForInternalSynth(juce::MidiMessage::noteOn(channel, transposedNote, velocityByte));
			}
		}

	}

	if (message.isNoteOff())
	{
		int note = message.getNoteNumber();
		const int channel = channelForHand(note);
		int transposedNote = juce::jlimit(MidiFacts::lowestNote, MidiFacts::highestNote, note + transposeValue);

		if (note != this->startNoteSetting && note != this->endNoteSetting)
			feedChordNote(note, false);

		juce::uint8 velocityByte = juce::MidiMessage::floatValueToMidiByte(message.getFloatVelocity());

		if (auto midiOut = midiDevice.getDeviceOUT().lock())
		{
			midiOut->sendMessageNow(juce::MidiMessage::noteOff(channel, transposedNote, velocityByte));
		}

		listeners.call(&MidiHandlerListener::noteOffReceived, note);
		listeners.call(&MidiHandlerListener::handleIncomingMessage, juce::MidiMessage::noteOff(channel, note, velocityByte));

		// Match the hand-split channel + transpose used for note-on so the internal synth releases it.
		queueForInternalSynth(juce::MidiMessage::noteOff(channel, transposedNote, velocityByte));
	}

	// Notes are fed to the internal synth on the correct hand-split channel above; pass everything
	// else (CC, pitch bend, aftertouch, ...) through raw so the synth still receives it.
	if (! message.isNoteOnOrOff())
		queueForInternalSynth(processedMessage);
}

void MidiHandler::getNextMidiBlock(juce::MidiBuffer& destBuffer, int startSample, int numSamples) {
	// Audio thread: never wait. The MIDI thread holds midiMutex while it sends to MIDI out and tells its listeners;
	// if it holds it now, these events go out with the next block (one buffer later) instead.
	const juce::ScopedTryLock lock(midiMutex);
	if (! lock.isLocked())
		return;
	destBuffer.addEvents(incomingMidiMessages, startSample, numSamples, InternalSynthQueue::noTimeShift);
	incomingMidiMessages.clear();
	//DBG("getNextMidiBlock: " << destBuffer.getNumEvents());

}

void MidiHandler::noteOnKeyboard(int note, juce::uint8 velocity) {
	bool isPlayable = false;
	const int channel = channelForHand(note);
	int transposedNote = juce::jlimit(MidiFacts::lowestNote, MidiFacts::highestNote, note + transposeValue);

	if (note != this->startNoteSetting && note != this->endNoteSetting)
		feedChordNote(note, true);

	const bool muteChordZone = muteChordZoneNote(note);   // Korg-style: drive the chord, don't sound the keys

	if (note != this->startNoteSetting && note!=this->endNoteSetting)
	{
		isPlayable = true;
	}
	else if(note==this->startNoteSetting)
	{
		if(onStartNoteSetting)
			onStartNoteSetting();
	}
	else if (note == this->endNoteSetting)
	{
		if (onEndNoteSetting)
			onEndNoteSetting();
	}

	if (auto midiOut = midiDevice.getDeviceOUT().lock())
	{
		if (isPlayable)
		{
			midiOut->sendMessageNow(juce::MidiMessage::pitchWheel(channel, MidiHandlerValues::pitchWheelCentre));
			if (! muteChordZone)
				midiOut->sendMessageNow(juce::MidiMessage::noteOn(channel, transposedNote, velocity));
		}
	}

	if (isPlayable)
	{
		listeners.call(&MidiHandlerListener::noteOnReceived, note);
		if (! muteChordZone)
		{
			listeners.call(&MidiHandlerListener::handleIncomingMessage, juce::MidiMessage::noteOn(channel, note, velocity));

			const juce::ScopedLock lock(midiMutex);
			queueForInternalSynth(juce::MidiMessage::noteOn(channel, transposedNote, velocity));
		}
	}
}

void MidiHandler::noteOffKeyboard(int note, juce::uint8 velocity) {
	const int channel = channelForHand(note);
	int transposedNote = juce::jlimit(MidiFacts::lowestNote, MidiFacts::highestNote, note + transposeValue);

	if (note != this->startNoteSetting && note != this->endNoteSetting)
		feedChordNote(note, false);

	if (auto midiOut = midiDevice.getDeviceOUT().lock())
	{
		midiOut->sendMessageNow(juce::MidiMessage::noteOff(channel, transposedNote,velocity));

	}
	listeners.call(&MidiHandlerListener::noteOffReceived,note);
	listeners.call(&MidiHandlerListener::handleIncomingMessage, juce::MidiMessage::noteOff(channel, note));

	const juce::ScopedLock lock(midiMutex);
	queueForInternalSynth(juce::MidiMessage::noteOff(channel, transposedNote, velocity));
} 

void MidiHandler::allOffKeyboard()
{
	for (int noteNumber {}; noteNumber < MidiFacts::noteCount; noteNumber++)
	{
		if (midiDevice.currentDeviceUSEDout == nullptr) return;

		midiDevice.currentDeviceUSEDout->sendMessageNow(juce::MidiMessage::noteOff(HandChannels::leftHand, noteNumber));
		midiDevice.currentDeviceUSEDout->sendMessageNow(juce::MidiMessage::noteOff(HandChannels::rightHand, noteNumber));
	}
}

void MidiHandler::setProgramNumber(int toSetNumber, const juce::String& choice) {
	if (choice.toLowerCase() == HandChoiceNames::left)
		this->programNumberLeftHand = toSetNumber;
	else if (choice.toLowerCase() == HandChoiceNames::right)
		this->programNumberRightHand = toSetNumber;

	if (auto midiOut = midiDevice.getDeviceOUT().lock())
	{
		if (instrumentHandler)
		{
			const auto& preset = instrumentHandler->getPreset(toSetNumber);

			applyInstrumentPreset(toSetNumber, preset, choice);
			juce::Thread::sleep(MidiHandlerValues::presetSettleMs);
		}
	}
}

int MidiHandler::getProgramNumberLeftHand()
{
	return programNumberLeftHand;
}

int MidiHandler::getProgramNumberRightHand()
{
	return programNumberRightHand;
}

void MidiHandler::set_start_end_notes(int start, int end)
{
	this->startNoteSetting = start;
	this->endNoteSetting = end;
}

void MidiHandler::set_left_right_bounds(int left, int right)
{
	this->leftHandBoundSetting = left;
	this->rightHandBoundSetting = right;
}

void MidiHandler::playBackSettingsChanged(const PlayBackSettings& settings)
{
	set_start_end_notes(settings.startNote, settings.endNote);
	set_left_right_bounds(settings.leftHandBound, settings.rightHandBound);
}

void MidiHandler::playBackSettingsTransposeChanged(int transposeValue)
{
	this->transposeValue = transposeValue;
	allOffKeyboard();
}

int MidiHandler::channelForHand(int note) const
{
	return (rightHandBoundSetting != MidiHandlerSettings::notSet && note >= rightHandBoundSetting) ? HandChannels::rightHand : HandChannels::leftHand;
}

void MidiHandler::setChordMode(ChordMode mode)
{
	chordMode.store(mode);
	chordDetector.setMode(mode);
}

bool MidiHandler::inChordZone(int note) const
{
	if (chordMode.load() == ChordMode::FullKeyboard)
		return true;
	// Split-zone modes (Fingered, Single-Finger): the left-hand zone (below the split). With no
	// split set, the whole keyboard is the left zone (matches channelForHand semantics).
	return (rightHandBoundSetting == MidiHandlerSettings::notSet) ? true : note < rightHandBoundSetting;
}

void MidiHandler::feedChordNote(int note, bool isOn)
{
	if (! inChordZone(note))
		return;

	if (isOn) chordDetector.noteOn(note);
	else      chordDetector.noteOff(note);

	ArrangerChord currentChord = chordDetector.current();

	// Chord Memory: when the zone empties to "no chord", hold the last chord (memory on) instead of
	// telling the engine to revert. With memory off, push the invalid chord so it reverts to the key.
	if (! currentChord.isValid() && chordMemory)
		return;

	// Always forward the current chord. We deliberately do NOT skip "same as last time": the engine
	// resets its chord to the style's home key on every Start, so re-pressing the same chord after a
	// 2nd Play must reach it again. Re-applying an identical chord is cheap and harmless.
	if (onChordChanged)
		onChordChanged(currentChord);
}

int MidiHandler::handlePlayableRange(const juce::String& vid, const juce::String& pid, int nrKeys, bool isKeyboardInput)
{
	if (nrKeys < int {} && !isKeyboardInput)
	{
		if (onAddCallBack)
		{
			onAddCallBack(vid, pid, [this, vid, pid](const juce::String& name, int keys)
				{
					setPlayableRange(keys);
				});
		}
		return PlayableRangeResult::askedForKeyCount;
	}
	else {
		setPlayableRange(nrKeys);
		return PlayableRangeResult::rangeApplied;
	}
}


void MidiHandler::applyInstrumentPreset(int programNumber, std::vector<std::pair<int, int>> ccValues, const juce::String& choice)
{
	int channel = HandChannels::leftHand;
	if (choice.toLowerCase() == HandChoiceNames::right)
		channel = HandChannels::rightHand;
	if (auto midiOut = midiDevice.getDeviceOUT().lock())
	{
		for (int noteNumber {}; noteNumber < MidiFacts::noteCount; ++noteNumber)
			midiOut->sendMessageNow(juce::MidiMessage::noteOff(channel, noteNumber));

		midiOut->sendMessageNow(juce::MidiMessage::programChange(channel, programNumber));
		listeners.call(&MidiHandlerListener::handleIncomingMessage, juce::MidiMessage::programChange(channel, programNumber));

	}
}

void MidiHandler::injectMidiMessage(const juce::MidiMessage& msg)
{
	queueForInternalSynth(msg);
}

void MidiHandler::queueForInternalSynth(const juce::MidiMessage& message)
{
	const juce::ScopedLock lock(midiMutex);
	if (internalSynthListening.load())
		incomingMidiMessages.addEvent(message, InternalSynthQueue::queuedAtBlockStart);
}

void MidiHandler::setInternalSynthListening(bool isListening)
{
	const juce::ScopedLock lock(midiMutex);
	incomingMidiMessages.clear();
	internalSynthListening.store(isListening);
}

void MidiHandler::injectCC(int channel, int ccNumber, int value)
{
	injectMidiMessage(juce::MidiMessage::controllerEvent(channel, ccNumber, juce::jlimit(MidiFacts::lowestControllerValue, MidiFacts::highestControllerValue, value)));
}

void MidiHandler::setPlayableRange(int nrKeys)
{
	for (const auto& span : KeyboardSizes::spans)
	{
		if (nrKeys == span.keyCount)
		{
			midiDevice.set_minNote(span.lowestNote);
			midiDevice.set_maxNote(span.highestNote);
			return;
		}
	}
}
