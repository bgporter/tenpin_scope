/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.
 */

#pragma once

#include <JuceHeader.h>

/// How long a request may go unanswered before it reads as no reply, in seconds.
constexpr double kNoReplySeconds = 3.0;

/// Where a request stands at a given time.
enum class RequestStatus
{
    /// Never asked, or forgotten since.
    none,
    /// Asked for and not sent yet.
    pending,
    /// Sent, and the reply has not come.
    waiting,
    /// Sent kNoReplySeconds ago with no reply. Not final: a reply that comes later still answers it.
    noReply,
    /// The device answered.
    answered,
    /// The device refused it: a NAK, or a Property Exchange error status.
    failed,
    /// It never reached the device: it could not be sent, or it had not gone out kNoReplySeconds after it was asked
    /// for. The app's doing, not the device's. Final: it is given up, not sent late, and nothing answers it.
    notSent
};

/**
 * @brief One request the app makes to a device, and how it stands: ask, sent, then answered, failed or no reply; or never sent at all
 * (see ADR 0005, and "No reply" and "Not sent" in the glossary). A child tree of what it is about (a resource has a Get and a Set,
 * a profile a switch, a subscription its own, a function block its inquiries and its ResourceList Get).
 *
 * An owner holds one request of each kind: asking again replaces the last one, whose reply then matches nothing.
 * Only these methods change a request's state.
 */
class Request : public cello::Object
{
public:
    static const inline juce::Identifier type { "Request" };

    /// A new request of this kind, not asked yet. A numbered one is a Property Exchange request: it goes out with a
    /// request ID, which the block's PeRequests hands out and matches its reply by.
    Request (const juce::Identifier& kind, bool numbered);
    Request (const juce::ValueTree& valueTree);
    Request (const Request& other);

    /// The owner's request of this kind, added (not asked yet) if it has none.
    static Request of (juce::ValueTree owner, const juce::Identifier& kind, bool numbered);

    /// True when \c since was more than kNoReplySeconds before \c at: the one place a wait is timed.
    static bool hasTimedOut (double since, double at) { return at - since > kNoReplySeconds; }

    /// @name The lifecycle
    ///@{
    /// Asks for it now, replacing whatever was asked before. \c on is what it asks for, for a request that turns
    /// something on or off (a profile switch, a subscription's start or end). Not sent within the timeout, it reads
    /// as not sent and is given up.
    void ask (double at, bool on = true);
    /// Asks for it to wait its turn, replacing whatever was asked before: unlike ask (), it never times out before it
    /// is sent (a Get waits for room among the block's requests). One still out keeps holding its request ID until
    /// the new one goes out, since the device may still be working on it; its reply now matches nothing.
    void queue ();
    /// Records that it went out now, with this request ID (-1 for a request that takes none).
    void sent (double at, int requestId = -1);
    /// The reply came: false (and nothing changes) unless it was sent and not answered yet. A reply that comes
    /// after it read as no reply still answers it.
    bool answered ();
    /// The device refused it: false (and nothing changes) unless it was asked or sent.
    bool failed (const juce::String& why);
    /// The send path could not send it: it reads as not sent from now on. False (and nothing changes) unless it was
    /// asked or sent.
    bool notSent ();
    /// Gives it up once it has gone kNoReplySeconds without a reply: a sent one no longer holds its
    /// request ID or counts as in flight, and still reads as no reply and can still be answered; one never sent is
    /// not sent late, and reads as not sent.
    void releaseIfTimedOut (double at);
    /// Forgets it, as if never asked.
    void reset ();
    ///@}

    RequestStatus status (double at);
    /// True from ask () or queue () until it is sent, unless it was given up.
    bool isPending () { return isPending (*this); }
    /// True once sent, until answered or failed: a late reply can still answer it.
    bool awaitsReply () { return phase_.get () == phaseSent; }
    /// Sent, not answered and not given up: it holds its request ID.
    bool isOut () { return isOut (*this); }
    /// Pending or out.
    bool isOpen () { return isPending () || isOut (); }
    /// It went out at some point (it may have been answered or failed since): what tells no reply from not sent.
    bool wentOut () { return wentOut (*this); }
    bool wasAnswered () { return phase_.get () == phaseAnswered; }

    juce::Identifier kind () { return kind_.get (); }
    /// When it was last asked or sent.
    double time () { return time_.get (); }
    int requestId () { return requestId_.get (); }
    /// What it asked for: true for on (a switch) or start (a subscription).
    bool on () { return on_.get (); }
    /// Why it failed, or empty.
    juce::String failure () { return failure_.get (); }
    /// How the device's answer broke the MIDI specs (see "Spec problem" in the glossary), or empty; cleared when it
    /// is asked or sent again.
    juce::StringArray specProblems () { return juce::StringArray::fromLines (specProblems_.get ()); }
    /// Notes these spec problems in its answer, after any noted already; each is noted once.
    void noteSpecProblems (const juce::StringArray& problems);
    /// The tree it is about: its owner.
    juce::ValueTree owner () const { return static_cast<juce::ValueTree> (*this).getParent (); }

    /// @name Read from a request's tree, without building a Request
    ///@{
    /// The owner's request of this kind, or an invalid tree if it has none.
    static juce::ValueTree find (const juce::ValueTree& owner, const juce::Identifier& kind);
    /// Never asked, or forgotten since.
    static bool isNotAsked (const juce::ValueTree& tree);
    static bool isPending (const juce::ValueTree& tree);
    static bool isOut (const juce::ValueTree& tree);
    /// Out, or queued again while out (see queue ()): its request ID is not to be handed out.
    static bool holdsId (const juce::ValueTree& tree);
    /// It can time out: releaseIfTimedOut () may have something to do.
    static bool canTimeOut (const juce::ValueTree& tree);
    /// It reads as no reply, or as not sent because it did not go out in time.
    static bool readsTimedOut (const juce::ValueTree& tree, double at);
    static bool wentOut (const juce::ValueTree& tree);
    /// Sent with a request ID, and not answered or failed: a reply carrying \c requestId may be its answer.
    static bool mayBeAnsweredBy (const juce::ValueTree& tree, int requestId);
    /// A Property Exchange request: it goes out with a request ID.
    static bool isNumbered (const juce::ValueTree& tree);
    static int requestIdOf (const juce::ValueTree& tree);
    static double timeOf (const juce::ValueTree& tree);
    ///@}

private:
    /// The steps; no reply is not one, it is a sent or pending one read at a later time.
    enum Phase
    {
        phaseNone     = 0,
        phasePending  = 1,
        phaseSent     = 2,
        phaseAnswered = 3,
        phaseFailed   = 4,
        /// The send path could not send it (one that timed out unsent stays pending, given up).
        phaseNotSent  = 5
    };

    MAKE_VALUE_MEMBER (juce::String, kind_, "");
    MAKE_VALUE_MEMBER (bool, numbered_, false);
    MAKE_VALUE_MEMBER (int, phase_, phaseNone);
    /// A pending one times out (see ask () and queue ()).
    MAKE_VALUE_MEMBER (bool, expires_, true);
    MAKE_VALUE_MEMBER (bool, on_, true);
    MAKE_VALUE_MEMBER (double, time_, 0.0);
    MAKE_VALUE_MEMBER (int, requestId_, -1);
    /// Given up by releaseIfTimedOut ().
    MAKE_VALUE_MEMBER (bool, released_, false);
    MAKE_VALUE_MEMBER (juce::String, failure_, "");
    /// One problem a line: a StringArray property would split one at its commas.
    MAKE_VALUE_MEMBER (juce::String, specProblems_, "");
};
