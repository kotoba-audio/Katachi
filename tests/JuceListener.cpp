// Initialises JUCE (message manager, needed by the APVTS) for the whole test run, and shuts it down
// before static destruction, so JUCE's leak detector sees a clean exit.

#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>

class JuceListener final : public Catch::EventListenerBase
{
public:
    using Catch::EventListenerBase::EventListenerBase;

    void testRunStarting (Catch::TestRunInfo const&) override { juce = std::make_unique<juce::ScopedJuceInitialiser_GUI>(); }
    void testRunEnded (Catch::TestRunStats const&) override { juce.reset(); }

private:
    std::unique_ptr<juce::ScopedJuceInitialiser_GUI> juce;
};

CATCH_REGISTER_LISTENER (JuceListener)
