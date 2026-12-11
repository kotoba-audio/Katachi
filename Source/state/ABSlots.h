#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace katachi
{
/** A/B comparison. The live parameters always belong to the active slot; the other slot is kept
    as a snapshot. A/B covers the EQ itself (every band and the output gain); the phase mode, the
    analyzer and the display range are global settings and are not switched.

    Message thread for every mutation; toValueTree / fromValueTree may run on any thread (they lock). */
class ABSlots
{
public:
    static constexpr const char* kTreeType = "ABSlots";

    /** IDs of the parameters stored in a slot. */
    static const juce::StringArray& slotParameterIds();

    /** Snapshot of the slot parameters as a ValueTree ("Slot", one property per parameter). */
    static juce::ValueTree capture (juce::AudioProcessorValueTreeState& state);
    /** Writes a snapshot back into the parameters (notifying the host). */
    static void apply (const juce::ValueTree& slot, juce::AudioProcessorValueTreeState& state);

    int getActive() const noexcept { return active; }

    /** Saves the live parameters into the active slot and loads the other one. */
    void switchTo (int slot, juce::AudioProcessorValueTreeState& state);

    /** Copies the live parameters into the inactive slot. */
    void copyActiveToOther (juce::AudioProcessorValueTreeState& state);

    /** Snapshot of the inactive slot (empty when it was never used). */
    juce::ValueTree getSlot (int slot) const;

    /** Serialises both slots; the active one is taken from the live parameters. */
    juce::ValueTree toValueTree (juce::AudioProcessorValueTreeState& state) const;

    /** Restores the slots and the active index (the live parameters come from the APVTS state). */
    void fromValueTree (const juce::ValueTree& tree);

    void clear();

private:
    mutable juce::CriticalSection lock;
    std::array<juce::ValueTree, 2> slots;
    int active = 0;
};
} // namespace katachi
