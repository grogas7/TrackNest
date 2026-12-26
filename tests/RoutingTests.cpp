#include "TestEdit.h"

#include "../src/Routing.h"

namespace te = tracktion;

class RoutingTests final : public juce::UnitTest
{
public:
    RoutingTests() : UnitTest ("Routing", "TrackNest") {}

    void runTest() override
    {
        testReturns();
        testFeedback();
        testSound();
        testRemoval();
    }

private:
    static float level (TestEdit& t)    { return t.getPeakDb (t.render(), 0.5, 1.5); }

    static void setLevel (te::AudioTrack& track, float db)      { track.getVolumePlugin()->setVolumeDb (db); }

    void testReturns()
    {
        beginTest ("Return tracks, sends and outputs can be undone");
        TestEdit t;
        auto* first = t.commands.addReturnTrack();
        auto* second = t.commands.addReturnTrack();
        expect (first != nullptr && second != nullptr);
        expectEquals (routing::getReturns (*t.edit).size(), 2);
        expect (routing::getBusInput (*first)->busNumber != routing::getBusInput (*second)->busNumber);
        expect (first->isSoloIsolate (false));

        expect (t.commands.addSend (t.track (0), *first));
        expect (! t.commands.addSend (t.track (0), *first), "only one send to each return");
        expect (! t.commands.addSend (t.track (0), t.track (1)), "not to an ordinary track");
        expectEquals (routing::getSends (t.track (0)).size(), 1);

        auto* send = routing::getSends (t.track (0)).getFirst();
        expect (! routing::isPreFader (t.track (0), *send));
        t.commands.setPreFader (t.track (0), *send, true);
        expect (routing::isPreFader (t.track (0), *send));
        t.commands.undo();
        expect (! routing::isPreFader (t.track (0), *send));
        t.commands.redo();
        t.commands.setPreFader (t.track (0), *send, false);
        expect (! routing::isPreFader (t.track (0), *send));

        t.commands.beginParameterChange (*send->gain);
        const auto before = send->gain->getCurrentValue();
        send->gain->setParameter (0.25f, juce::sendNotification);
        t.commands.undo();
        expectWithinAbsoluteError (send->gain->getCurrentValue(), before, 0.001f, "send level");

        t.commands.removeSend (*send);
        expect (routing::getSends (t.track (0)).isEmpty());
        t.commands.undo();
        expectEquals (routing::getSends (t.track (0)).size(), 1);

        expect (t.commands.setOutput (t.track (1), second));
        expect (t.track (1).getOutput().getDestinationTrack() == second);
        t.commands.undo();
        expect (t.track (1).getOutput().getDestinationTrack() == nullptr);
        expect (t.track (1).getOutput().usesDefaultAudioOut());
        t.commands.redo();
        expect (t.track (1).getOutput().getDestinationTrack() == second);
    }

    void testFeedback()
    {
        beginTest ("Routes that would feed back are refused");
        TestEdit t;
        auto& a = *t.commands.addReturnTrack();
        auto& b = *t.commands.addReturnTrack();
        auto& c = *t.commands.addReturnTrack();

        expect (! t.commands.setOutput (a, &a), "output to itself");
        expect (! t.commands.addSend (a, a), "send to itself");

        expect (t.commands.addSend (a, b));
        expect (! t.commands.setOutput (b, &a), "output back along a send");
        expect (! t.commands.addSend (b, a), "send back along a send");

        expect (t.commands.setOutput (b, &c));
        expect (! t.commands.addSend (c, a), "all the way round");
        expect (! t.commands.setOutput (c, &a), "all the way round");

        // Two ways to the same place are not a loop.
        expect (t.commands.addSend (a, c));
        expect (t.commands.setOutput (a, &c));
    }

    void testSound()
    {
        beginTest ("Sends and outputs carry sound");
        TestEdit t;
        t.edit->getMasterVolumePlugin()->setVolumeDb (0.0f);
        t.addTone (0, 0.0);
        const auto dry = level (t);

        auto& bus = *t.commands.addReturnTrack();
        t.commands.addSend (t.track (0), bus);
        auto& send = *routing::getSends (t.track (0)).getFirst();
        expectWithinAbsoluteError (level (t), dry + 6.02f, 0.2f, "dry and an equal send add up");

        setLevel (bus, -12.0f);
        expectWithinAbsoluteError (level (t), dry + 1.94f, 0.2f, "return fader");
        setLevel (bus, 0.0f);

        setLevel (t.track (0), -100.0f);
        expect (level (t) < -90.0f, "a send after the fader goes down with it");
        t.commands.setPreFader (t.track (0), send, true);
        expectWithinAbsoluteError (level (t), dry, 0.2f, "one before it does not");
        send.setGainDb (-10.0f);
        expectWithinAbsoluteError (level (t), dry - 10.0f, 0.2f, "send level");

        t.commands.setMuted (t.track (0), true);
        expect (level (t) < -90.0f, "a muted track sends nothing");
        t.commands.setMuted (t.track (0), false);

        t.commands.setSoloed (t.track (0), true);
        expectWithinAbsoluteError (level (t), dry - 10.0f, 0.2f, "solo keeps the return");
        t.commands.setSoloed (t.track (0), false);

        t.commands.removeSend (send);
        setLevel (t.track (0), 0.0f);
        t.commands.setOutput (t.track (0), &bus);
        expectWithinAbsoluteError (level (t), dry, 0.2f, "as an output");
        setLevel (bus, -20.0f);
        expectWithinAbsoluteError (level (t), dry - 20.0f, 0.2f, "through the return's fader");
    }

    void testRemoval()
    {
        beginTest ("Removing tracks leaves the others connected");
        TestEdit t;
        t.edit->getMasterVolumePlugin()->setVolumeDb (0.0f);
        t.addTone (1, 0.0);
        auto& first = *t.commands.addReturnTrack();
        auto& second = *t.commands.addReturnTrack();
        const auto secondID = second.itemID;
        auto& source = t.track (1);
        t.commands.setOutput (source, &second);
        const auto expected = level (t);

        // Everything after the removed track gets a new number.
        t.commands.removeTrack (t.track (0));
        expect (source.getOutput().getDestinationTrack() == &second, "still the same return");
        t.commands.undo();
        expect (source.getOutput().getDestinationTrack() == &second, "after undo");
        t.commands.redo();
        expect (source.getOutput().getDestinationTrack() == &second, "after redo");
        t.commands.undo();

        t.commands.removeTrack (first);
        expect (source.getOutput().getDestinationTrack() == &second);

        t.commands.addSend (source, *t.commands.addReturnTrack());
        t.commands.removeSend (*routing::getSends (source).getFirst());

        t.commands.removeTrack (second);
        expect (source.getOutput().usesDefaultAudioOut(), "back to the master");
        expectWithinAbsoluteError (level (t), expected, 0.2f, "still heard");

        t.commands.undo();
        auto* restored = source.getOutput().getDestinationTrack();
        expect (restored != nullptr && restored->itemID == secondID, "undo reconnects it");
        expectWithinAbsoluteError (level (t), expected, 0.2f, "and is heard through it");

        beginTest ("Removing a return takes the sends to it along");
        t.commands.setOutput (source, nullptr);
        t.commands.addSend (source, *restored);
        t.commands.removeTrack (*restored);
        expect (routing::getSends (source).isEmpty());
        t.commands.undo();
        expectEquals (routing::getSends (source).size(), 1);
    }
};

static RoutingTests routingTests;
