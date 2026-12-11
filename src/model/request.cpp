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

#include "request.h"

Request::Request (const juce::Identifier& theKind, bool isNumberedRequest)
: cello::Object { type.toString (), nullptr }
{
    kind_     = theKind.toString ();
    numbered_ = isNumberedRequest;
}

Request::Request (const juce::ValueTree& valueTree)
: cello::Object { type.toString (), valueTree }
{
}

Request::Request (const Request& other)
: cello::Object { type.toString (), other }
{
}

juce::ValueTree Request::find (const juce::ValueTree& owner, const juce::Identifier& kind)
{
    for (const auto& child : owner)
        if (child.hasType (type) && child.getProperty (kind_Id).toString () == kind.toString ())
            return child;
    return {};
}

Request Request::of (juce::ValueTree owner, const juce::Identifier& kind, bool numbered)
{
    if (const auto existing = find (owner, kind); existing.isValid ())
        return Request { existing };
    Request added { kind, numbered };
    owner.appendChild (added, nullptr);
    return added;
}

void Request::ask (double at, bool on)
{
    phase_     = phasePending;
    expires_   = true;
    on_        = on;
    time_      = at;
    requestId_ = -1;
    released_  = false;
    failure_   = "";
    specProblems_ = "";
}

void Request::queue ()
{
    if (!isOut ())
        requestId_ = -1;
    phase_     = phasePending;
    expires_   = false;
    released_  = false;
    failure_   = "";
    specProblems_ = "";
}

void Request::sent (double at, int requestId)
{
    phase_     = phaseSent;
    time_      = at;
    requestId_ = requestId;
    released_  = false;
    failure_   = "";
    specProblems_ = "";
}

bool Request::answered ()
{
    if (phase_.get () != phaseSent)
        return false;
    phase_ = phaseAnswered;
    return true;
}

bool Request::failed (const juce::String& why)
{
    if (phase_.get () != phasePending && phase_.get () != phaseSent)
        return false;
    phase_   = phaseFailed;
    failure_ = why;
    return true;
}

bool Request::notSent ()
{
    if (phase_.get () != phasePending && phase_.get () != phaseSent)
        return false;
    phase_ = phaseNotSent;
    return true;
}

void Request::noteSpecProblems (const juce::StringArray& problems)
{
    if (problems.isEmpty ())
        return;
    // a device that breaks a rule in every message should not make the list grow without end
    auto all = specProblems ();
    all.addArray (problems);
    all.removeDuplicates (false);
    specProblems_ = all.joinIntoString ("\n");
}

void Request::releaseIfTimedOut (double at)
{
    if (canTimeOut (*this) && hasTimedOut (time_.get (), at))
        released_ = true;
}

void Request::reset ()
{
    phase_     = phaseNone;
    expires_   = true;
    requestId_ = -1;
    released_  = false;
    failure_   = "";
    specProblems_ = "";
}

RequestStatus Request::status (double at)
{
    switch (phase_.get ())
    {
        case phasePending:
            if (!expires_.get ())
                return RequestStatus::pending;
            return released_.get () || hasTimedOut (time_.get (), at) ? RequestStatus::notSent : RequestStatus::pending;
        case phaseSent:
            return released_.get () || hasTimedOut (time_.get (), at) ? RequestStatus::noReply : RequestStatus::waiting;
        case phaseAnswered: return RequestStatus::answered;
        case phaseFailed: return RequestStatus::failed;
        case phaseNotSent: return RequestStatus::notSent;
        default: break;
    }
    return RequestStatus::none;
}

namespace
{
int phaseOf (const juce::ValueTree& tree, const juce::Identifier& id)
{
    return static_cast<int> (tree.getProperty (id, 0));
}
} // namespace

bool Request::isNotAsked (const juce::ValueTree& tree)
{
    return phaseOf (tree, phase_Id) == phaseNone;
}

int Request::requestIdOf (const juce::ValueTree& tree)
{
    return static_cast<int> (tree.getProperty (requestId_Id, -1));
}

double Request::timeOf (const juce::ValueTree& tree)
{
    return static_cast<double> (tree.getProperty (time_Id, 0.0));
}

bool Request::isPending (const juce::ValueTree& tree)
{
    return phaseOf (tree, phase_Id) == phasePending && !static_cast<bool> (tree.getProperty (released_Id));
}

bool Request::isOut (const juce::ValueTree& tree)
{
    return phaseOf (tree, phase_Id) == phaseSent && !static_cast<bool> (tree.getProperty (released_Id));
}

bool Request::holdsId (const juce::ValueTree& tree)
{
    if (static_cast<bool> (tree.getProperty (released_Id)) || requestIdOf (tree) < 0)
        return false;
    const int phase = phaseOf (tree, phase_Id);
    return phase == phaseSent || phase == phasePending;
}

bool Request::canTimeOut (const juce::ValueTree& tree)
{
    return isOut (tree) || (isPending (tree) && static_cast<bool> (tree.getProperty (expires_Id, true)));
}

bool Request::wentOut (const juce::ValueTree& tree)
{
    const int phase = phaseOf (tree, phase_Id);
    return phase == phaseSent || phase == phaseAnswered || phase == phaseFailed;
}

bool Request::readsTimedOut (const juce::ValueTree& tree, double at)
{
    const int phase = phaseOf (tree, phase_Id);
    if (phase != phasePending && phase != phaseSent)
        return false;
    if (phase == phasePending && !static_cast<bool> (tree.getProperty (expires_Id, true)))
        return false;
    return static_cast<bool> (tree.getProperty (released_Id))
           || hasTimedOut (static_cast<double> (tree.getProperty (time_Id)), at);
}

bool Request::mayBeAnsweredBy (const juce::ValueTree& tree, int requestId)
{
    return phaseOf (tree, phase_Id) == phaseSent && requestId >= 0
           && static_cast<int> (tree.getProperty (requestId_Id, -1)) == requestId;
}

bool Request::isNumbered (const juce::ValueTree& tree)
{
    return tree.hasType (type) && static_cast<bool> (tree.getProperty (numbered_Id));
}

#if RUN_UNIT_TESTS
#include "test/test_Request.inl"
#endif
