#include "ABSlots.h"

#include "Parameters.h"

namespace katachi
{
const juce::StringArray& ABSlots::slotParameterIds()
{
    static const juce::StringArray ids = []
    {
        juce::StringArray list;

        for (int b = 0; b < kMaxBands; ++b)
            for (const char* name : { params::kUsed, params::kEnabled, params::kType, params::kFreq,
                                      params::kGain, params::kQ, params::kSlope })
                list.add (params::bandId (b, name));

        list.add (params::kOutputGain);
        return list;
    }();

    return ids;
}

juce::ValueTree ABSlots::capture (juce::AudioProcessorValueTreeState& state)
{
    juce::ValueTree slot ("Slot");

    for (const auto& id : slotParameterIds())
        if (auto* p = state.getParameter (id))
            slot.setProperty (juce::Identifier (id), p->convertFrom0to1 (p->getValue()), nullptr);

    return slot;
}

void ABSlots::apply (const juce::ValueTree& slot, juce::AudioProcessorValueTreeState& state)
{
    if (! slot.isValid())
        return;

    for (const auto& id : slotParameterIds())
    {
        auto* p = state.getParameter (id);
        const juce::Identifier key (id);

        if (p == nullptr)
            continue;

        // Missing properties fall back to the default, so an old or partial slot still loads cleanly.
        const float value = slot.hasProperty (key) ? (float) slot.getProperty (key)
                                                   : p->convertFrom0to1 (p->getDefaultValue());
        params::setValue (*p, value);
    }
}

void ABSlots::switchTo (int slot, juce::AudioProcessorValueTreeState& state)
{
    slot = juce::jlimit (0, 1, slot);
    juce::ValueTree toLoad;

    {
        const juce::ScopedLock sl (lock);

        if (slot == active)
            return;

        slots[(size_t) active] = capture (state);

        // First visit of a slot: it starts as a copy of the current settings.
        if (! slots[(size_t) slot].isValid())
            slots[(size_t) slot] = slots[(size_t) active].createCopy();

        active = slot;
        toLoad = slots[(size_t) slot];
    }

    apply (toLoad, state);
}

void ABSlots::copyActiveToOther (juce::AudioProcessorValueTreeState& state)
{
    const juce::ScopedLock sl (lock);
    slots[(size_t) (1 - active)] = capture (state);
}

juce::ValueTree ABSlots::getSlot (int slot) const
{
    const juce::ScopedLock sl (lock);
    return slots[(size_t) juce::jlimit (0, 1, slot)];
}

juce::ValueTree ABSlots::toValueTree (juce::AudioProcessorValueTreeState& state) const
{
    const juce::ScopedLock sl (lock);
    juce::ValueTree tree (kTreeType);
    tree.setProperty ("active", active, nullptr);

    for (int i = 0; i < 2; ++i)
    {
        auto slot = i == active ? capture (state) : slots[(size_t) i].createCopy();

        if (slot.isValid())
        {
            slot.setProperty ("index", i, nullptr);
            tree.appendChild (slot, nullptr);
        }
    }

    return tree;
}

void ABSlots::fromValueTree (const juce::ValueTree& tree)
{
    const juce::ScopedLock sl (lock);
    slots = {};
    active = 0;

    if (! tree.hasType (kTreeType))
        return;

    active = juce::jlimit (0, 1, (int) tree.getProperty ("active", 0));

    for (const auto& child : tree)
    {
        const int index = (int) child.getProperty ("index", -1);

        if (child.hasType ("Slot") && (index == 0 || index == 1))
        {
            auto copy = child.createCopy();
            copy.removeProperty ("index", nullptr);
            slots[(size_t) index] = copy;
        }
    }
}

void ABSlots::clear()
{
    const juce::ScopedLock sl (lock);
    slots = {};
    active = 0;
}
} // namespace katachi
