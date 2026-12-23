// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "savedCapture.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/utility.h"

namespace scope
{

namespace
{
constexpr auto manifestName = "manifest.xml";
constexpr auto formatName   = "10-Pin Scope capture";
constexpr int maxDeltaTicks = 0xFFFFF;
constexpr int compressionLevel = 6;

juce::String directionName (Direction direction)
{
    return direction == Direction::rx ? "received" : "sent";
}

void writePacket (juce::OutputStream& out, const Packet& packet)
{
    for (int i = 0; i < packet.size (); ++i)
        out.writeIntBigEndian (static_cast<int> (packet.word (i)));
}

/// Writes \c packet after the clockstamps for \c delta ticks. Each maximum value says another follows, and has a
/// NOOP after it to restart the count (M2-116 3.2.2).
void writeTimed (juce::OutputStream& out, int64_t delta, const Packet& packet)
{
    for (; delta >= maxDeltaTicks; delta -= maxDeltaTicks)
    {
        writePacket (out, DeltaTicksSinceLast (maxDeltaTicks));
        writePacket (out, Packet {}); // NOOP
    }
    writePacket (out, DeltaTicksSinceLast (static_cast<int> (delta)));
    writePacket (out, packet);
}

juce::Result writeWhole (const juce::File& file, const juce::MemoryOutputStream& content)
{
    {
        juce::FileOutputStream out { file };
        if (out.failedToOpen ())
            return out.getStatus ();
        out.write (content.getData (), content.getDataSize ());
        out.flush ();
        if (out.getStatus ().failed ())
            return out.getStatus ();
    }
    // a short write, as on a full disk, is not in the stream's status
    if (file.getSize () != static_cast<juce::int64> (content.getDataSize ()))
        return juce::Result::fail ("Couldn't write all of " + file.getFileName ());
    return juce::Result::ok ();
}

/// The bytes of a stream's clip-style file.
juce::MemoryBlock clipOf (const SavedCapture::Stream& stream)
{
    juce::MemoryOutputStream out;
    out.write ("SMF2CLIP", 8);
    writeTimed (out, 0, DeltaTicksPerQuarter (SavedCapture::ticksPerQuarterNote));
    writeTimed (out, 0, SetTempo (MidiGroup { 1 }, 120.0));
    writeTimed (out, 0, StartOfClip ());
    int64_t written = 0;
    for (const auto& packet : stream.packets)
    {
        // never back in time: a packet stamped before the one ahead of it is written as at the same time
        const auto ticks = std::max (written, static_cast<int64_t> (std::llround (packet.timestamp
                                                                                * SavedCapture::ticksPerSecond)));
        writeTimed (out, ticks - written, packet);
        written = ticks;
    }
    writeTimed (out, 0, EndOfClip ());
    return out.getMemoryBlock ();
}

juce::String clipName (const SavedCapture::Stream& stream)
{
    return "endpoint-" + juce::String (stream.endpointIndex) + "-" + directionName (stream.direction) + ".midi2";
}

/// The runs as "file:packets", each file by its place in the manifest's list.
juce::String orderText (const std::vector<SavedCapture::Run>& order)
{
    juce::MemoryOutputStream out;
    for (const auto& run : order)
    {
        if (out.getDataSize () > 0)
            out << " ";
        out << juce::String (run.stream) << ":" << juce::String (run.numPackets);
    }
    return out.toUTF8 ();
}

juce::XmlElement manifestOf (const SavedCapture& saved)
{
    juce::XmlElement manifest { "Capture" };
    manifest.setAttribute ("format", formatName);
    manifest.setAttribute ("formatVersion", SavedCapture::formatVersion);

    auto* files = manifest.createNewChildElement ("Files");
    for (const auto& stream : saved.streams)
    {
        auto* file = files->createNewChildElement ("File");
        file->setAttribute ("name", clipName (stream));
        file->setAttribute ("endpoint", stream.endpointIndex);
        file->setAttribute ("direction", directionName (stream.direction));
        file->setAttribute ("packets", juce::String (stream.packets.size ()));
    }
    manifest.createNewChildElement ("Order")->addTextElement (orderText (saved.order));

    auto* gaps = manifest.createNewChildElement ("Gaps");
    for (const auto& gap : saved.gaps)
    {
        auto* element = gaps->createNewChildElement ("Gap");
        element->setAttribute ("endpoint", gap.endpointIndex);
        element->setAttribute ("packetsBefore", juce::String (gap.packetsBefore));
    }

    auto* profiles = manifest.createNewChildElement ("StartingProfiles");
    for (const auto& [endpointIndex, profile] : saved.startingProfiles)
    {
        auto* element = profiles->createNewChildElement ("Profile");
        element->setAttribute ("endpoint", endpointIndex);
        element->setAttribute ("id", profile.id.toHex ());
        element->setAttribute ("address", profile.address);
        element->setAttribute ("group", profile.group);
        element->setAttribute ("channels", profile.channels);
        element->setAttribute ("firstGroup", profile.firstGroup);
        element->setAttribute ("numGroups", profile.numGroups);
        element->setAttribute ("foundOn", profile.foundOn ? 1 : 0);
    }

    auto* forgottenProfiles = manifest.createNewChildElement ("ForgottenProfiles");
    for (const auto& forgotten : saved.forgottenProfiles)
    {
        auto* element = forgottenProfiles->createNewChildElement ("Forgotten");
        element->setAttribute ("endpoint", forgotten.endpointIndex);
        element->setAttribute ("firstGroup", forgotten.firstGroup);
        element->setAttribute ("numGroups", forgotten.numGroups);
        element->setAttribute ("packetsBefore", juce::String (forgotten.packetsBefore));
    }

    if (auto endpoints = saved.endpoints.createXml ())
        manifest.addChildElement (endpoints.release ());
    return manifest;
}

/// The whole zip file; false if it could not be made.
bool zipTo (juce::OutputStream& out, const SavedCapture& saved)
{
    juce::ZipFile::Builder zip;
    const auto now = juce::Time::getCurrentTime ();
    const auto add = [&] (const juce::String& name, juce::MemoryBlock&& content)
    { zip.addEntry (std::make_unique<juce::MemoryInputStream> (std::move (content)), compressionLevel, name, now); };

    juce::MemoryOutputStream manifest;
    manifestOf (saved).writeTo (manifest);
    add (manifestName, manifest.getMemoryBlock ());
    for (const auto& stream : saved.streams)
        add (clipName (stream), clipOf (stream));
    return zip.writeToStream (out, nullptr);
}
} // namespace

SavedCapture snapshotOf (const Capture& capture, juce::ValueTree endpoints)
{
    const auto& log       = capture.log;
    const auto& gaps      = capture.ingest.gaps ();
    const auto& forgotten = capture.ingest.forgottenProfiles ();

    SavedCapture saved;
    saved.endpoints        = std::move (endpoints);
    saved.startingProfiles = capture.ingest.startingProfiles ();

    std::map<std::pair<int, Direction>, size_t> streamOf;
    size_t numPackets = 0;
    double zero       = 0.0;
    auto gap          = gaps.begin ();
    auto forgot       = forgotten.begin ();
    // both are in capture order: those that came before the record at seq, or before the end of the log
    const auto addMarksUpTo = [&] (uint64_t seq)
    {
        for (; forgot != forgotten.end () && forgot->sequence <= seq; ++forgot)
            saved.forgottenProfiles.push_back (
                { forgot->endpointIndex, forgot->firstGroup, forgot->numGroups, numPackets });
        for (; gap != gaps.end () && gap->sequence <= seq; ++gap)
            saved.gaps.push_back ({ gap->endpointIndex, numPackets });
    };
    for (auto seq = log.firstSequence (); seq < log.endSequence (); ++seq)
    {
        addMarksUpTo (seq);
        if (log.kind (seq) != RecordKind::packet)
            continue;
        const auto packet = log.packet (seq);
        // the capture clock starts at zero, but a packet that arrived before the first one recorded is before it
        zero = std::min (zero, packet.timestamp);

        const auto [found, isNew] =
            streamOf.try_emplace ({ packet.endpointIndex, packet.direction }, saved.streams.size ());
        const auto stream = found->second;
        if (isNew)
            saved.streams.push_back ({ packet.endpointIndex, packet.direction, {} });
        saved.streams[stream].packets.push_back (packet);
        if (saved.order.empty () || saved.order.back ().stream != stream)
            saved.order.push_back ({ stream, 0 });
        ++saved.order.back ().numPackets;
        ++numPackets;
    }
    addMarksUpTo (log.endSequence ());

    for (auto& stream : saved.streams)
        for (auto& packet : stream.packets)
            packet.timestamp -= zero;
    return saved;
}

juce::Result write (const SavedCapture& saved, const juce::File& file)
{
    juce::MemoryOutputStream zip;
    if (!zipTo (zip, saved))
        return juce::Result::fail ("Couldn't make " + file.getFileName ());

    // written beside the destination, so it is only ever seen there complete; deleted if it isn't moved there
    const juce::TemporaryFile partial { file, file.getSiblingFile ("." + file.getFileName () + ".saving-"
                                                                   + juce::Uuid ().toString ()) };
    if (const auto result = writeWhole (partial.getFile (), zip); result.failed ())
        return result;
    if (!partial.overwriteTargetFileWithTemporary ())
        return juce::Result::fail ("Couldn't create " + file.getFullPathName ());
    return juce::Result::ok ();
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_SavedCapture.inl"
#endif
