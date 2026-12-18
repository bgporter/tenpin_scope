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


#include "appEndpoint.h"

juce::String randomProductInstanceId ()
{
    auto& random = juce::Random::getSystemRandom ();
    juce::String id;
    for (int i = 0; i < 16; ++i)
        id << juce::String::charToString ("0123456789ABCDEF"[random.nextInt (16)]);
    return id;
}

AppEndpoint::AppEndpoint (AppEndpointSettings theSettings, AppEndpointState theState, Publisher& thePublisher,
                          scope::CiDeviceIdentity theIdentity, Hooks theHooks)
: settings { theSettings }
, state { theState }
, publisher { thePublisher }
, identity { theIdentity }
, hooks { std::move (theHooks) }
{
    const auto& m          = identity.manufacturer;
    const auto& r          = identity.revision;
    state.manufacturerId   = (m[0] << 16) | (m[1] << 8) | m[2];
    state.deviceFamily     = identity.family;
    state.modelNumber      = identity.model;
    state.softwareRevision = (r[0] << 24) | (r[1] << 16) | (r[2] << 8) | r[3];
    settings.publish.onPropertyChange ([this] (const juce::Identifier&) { update (Cause::user); });
}

AppEndpoint::~AppEndpoint ()
{
    // the publisher may be gone by now: whoever holds both stops first
    settings.publish.onPropertyChange (nullptr);
}

void AppEndpoint::start ()
{
    update (Cause::launch);
}

void AppEndpoint::serviceChanged ()
{
    update (Cause::service);
}

void AppEndpoint::stop ()
{
    if (!state.published.get ())
        return;
    publisher.unpublish ();
    state.published = false;
    if (hooks.withdrawn)
        hooks.withdrawn ();
    if (hooks.unpublished)
        hooks.unpublished ();
}

void AppEndpoint::heardOf (const scope::CiDeviceIdentity& other, const juce::String& productInstanceId,
                           bool listedBeforeOurs)
{
    // unique per manufacturer, family and model (M2-104-UM 7.1.5): the revision doesn't matter
    const bool sameModel = other.manufacturer == identity.manufacturer && other.family == identity.family
                           && other.model == identity.model;
    if (!state.published.get () || !listedBeforeOurs || !sameModel
        || productInstanceId != state.productInstanceId.get ())
        return;

    const auto fresh = freshProductInstanceId (productInstanceId);
    publisher.unpublish ();
    state.published         = false;
    state.productInstanceId = fresh;
    if (hooks.withdrawn)
        hooks.withdrawn ();
    if (publisher.publish (description ()))
    {
        state.published = true;
        if (hooks.published)
            hooks.published (description ());
    }
    else
    {
        state.reason = static_cast<int> (PublishReason::failed);
        if (hooks.unpublished)
            hooks.unpublished ();
    }
}

StreamDescription AppEndpoint::description () const
{
    return { settings.name.get (), identity, state.productInstanceId.get () };
}

void AppEndpoint::update (Cause cause)
{
    const bool wasPublished = state.published.get ();
    auto reason             = publisher.availability ();
    const bool wanted       = settings.publish.get ();

    if (wanted && reason == PublishReason::available && !wasPublished)
    {
        state.productInstanceId = chooseProductInstanceId ();
        if (publisher.publish (description ()))
        {
            state.published = true;
            if (hooks.published)
                hooks.published (description ());
        }
        else
            reason = PublishReason::failed;
    }
    else if (wasPublished && (!wanted || reason != PublishReason::available))
        stop ();
    state.reason = static_cast<int> (reason);

    // only what the user didn't do is news
    const auto name = settings.name.get ();
    if (!wanted || cause == Cause::user)
        return;
    if (cause == Cause::launch && !state.published.get ())
        say ("Couldn't publish " + name + ": " + publishReasonText (reason) + ".");
    else if (cause == Cause::service && wasPublished && !state.published.get ())
        say (name + " is no longer published: " + publishReasonText (reason) + ".");
    else if (cause == Cause::service && !wasPublished && state.published.get ())
        say (name + " is published again.");
}

juce::String AppEndpoint::chooseProductInstanceId ()
{
    // Another instance on this machine holds the saved one: a fresh one for this run, and nothing saved over the one
    // it publishes. Holding it is what tells two instances on one machine apart; the list can't always show another
    // app's identity (macOS, see #84).
    auto saved = settings.productInstanceId.get ();
    if (!publisher.claimSavedProductInstanceId ())
        return freshProductInstanceId (saved);
    if (saved.isEmpty ())
    {
        saved                      = randomProductInstanceId ();
        settings.productInstanceId = saved;
    }
    // an endpoint the system lists has it: a fresh one for this run only
    if (publisher.isTaken (identity, saved))
        return freshProductInstanceId (saved);
    return saved;
}

juce::String AppEndpoint::freshProductInstanceId (const juce::String& avoiding) const
{
    juce::String fresh;
    do
        fresh = randomProductInstanceId ();
    while (fresh == avoiding || publisher.isTaken (identity, fresh));
    return fresh;
}

void AppEndpoint::say (const juce::String& text)
{
    if (hooks.say)
        hooks.say (text);
}

#if RUN_UNIT_TESTS
#include "test/test_AppEndpoint.inl"
#endif
