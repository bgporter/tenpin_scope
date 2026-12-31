// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "savedCapture.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <set>

#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/utility.h"
#include "utility/stagingFolder.h"

namespace scope
{

namespace
{
constexpr auto manifestName = "manifest.xml";
constexpr auto formatName   = "10-Pin Scope capture";
constexpr int maxDeltaTicks = 0xFFFFF;
constexpr int compressionLevel = 6;
constexpr auto clipHeader      = "SMF2CLIP";
constexpr int clipHeaderSize   = 8;
/// As many as the capture log's records can tell apart.
constexpr int maxEndpoints = 0x8000;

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

/// What every packet file starts with: the length of a tick, the tempo and Start of Clip.
std::array<Packet, 3> clipOpening ()
{
    return { DeltaTicksPerQuarter (SavedCapture::ticksPerQuarterNote), SetTempo (MidiGroup { 1 }, 120.0),
             StartOfClip () };
}

/// The bytes of a stream's clip-style file.
juce::MemoryBlock clipOf (const SavedCapture::Stream& stream)
{
    juce::MemoryOutputStream out;
    out.write (clipHeader, clipHeaderSize);
    for (const auto& packet : clipOpening ())
        writeTimed (out, 0, packet);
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

juce::Result damaged (const juce::String& what)
{
    return juce::Result::fail ("The file is damaged: " + what + ".");
}

/// Reads the UMPs of a packet file one after the other.
class PacketReader
{
public:
    PacketReader (const void* data, size_t numBytes)
    : in { data, numBytes, false }
    {
    }

    bool readHeader ()
    {
        std::array<char, clipHeaderSize> header {};
        return in.read (header.data (), clipHeaderSize) == clipHeaderSize
               && std::equal (header.begin (), header.end (), clipHeader);
    }

    /// The next UMP and how many ticks it is after the one before; nothing if the file ends first, or has something
    /// other than a clockstamp in front of it.
    struct Timed
    {
        int64_t delta { 0 };
        Packet packet;
    };
    std::optional<Timed> next ()
    {
        Timed timed;
        for (;;)
        {
            const auto stamp = nextPacket ();
            if (!stamp || !isClockstamp (*stamp))
                return std::nullopt;
            const auto packet = nextPacket ();
            if (!packet)
                return std::nullopt;
            const auto ticks = DeltaTicksSinceLast { *stamp }.ticks ();
            timed.delta += ticks;
            timed.packet = *packet;
            // a maximum value says another follows; what is between them is only there to restart the count
            if (ticks < maxDeltaTicks)
                return timed;
        }
    }

    bool atEnd () { return in.isExhausted (); }

private:
    static bool isClockstamp (const Packet& packet)
    {
        return packet.messageType () == MessageTypes::utility
               && Utility { packet }.status () == UmpValues::Utility::deltaClockstampSinceLastEvent;
    }

    std::optional<Packet> nextPacket ()
    {
        Packet::Words words {};
        int count = 1;
        for (int i = 0; i < count; ++i)
        {
            if (in.getNumBytesRemaining () < 4)
                return std::nullopt;
            words[static_cast<size_t> (i)] = static_cast<uint32_t> (in.readIntBigEndian ());
            if (i == 0)
                count = Packet { words }.size ();
        }
        return Packet { words };
    }

    juce::MemoryInputStream in;
};

/// Reads the captured packets of a packet file into \c stream; false if it is not laid out as clipOf () writes one,
/// or does not have \c numPackets of them.
bool readClip (const juce::MemoryBlock& data, size_t numPackets, SavedCapture::Stream& stream)
{
    PacketReader reader { data.getData (), data.getSize () };
    if (!reader.readHeader ())
        return false;
    for (const auto& expected : clipOpening ())
        if (const auto found = reader.next (); !found || found->packet.words () != expected.words ())
            return false;

    int64_t ticks = 0;
    for (size_t i = 0; i < numPackets; ++i)
    {
        const auto found = reader.next ();
        // the last packet is the End of Clip, so one that ends the file is not a captured one
        if (!found || reader.atEnd ())
            return false;
        ticks += found->delta;
        auto packet          = found->packet;
        packet.timestamp     = static_cast<double> (ticks) / SavedCapture::ticksPerSecond;
        packet.endpointIndex = stream.endpointIndex;
        packet.direction     = stream.direction;
        stream.packets.push_back (packet);
    }
    const auto last = reader.next ();
    return last && last->packet.words () == EndOfClip ().words () && reader.atEnd ();
}

/// A whole number, zero or more, from the manifest; nothing if it is anything else.
std::optional<size_t> countFrom (const juce::String& text)
{
    if (text.isEmpty () || text.length () > 15 || !text.containsOnly ("0123456789"))
        return std::nullopt;
    return static_cast<size_t> (text.getLargeIntValue ());
}

/// Reads the manifest's attributes, remembering whether any was missing or out of range.
class ManifestReader
{
public:
    explicit ManifestReader (std::set<int> theEndpoints)
    : endpoints { std::move (theEndpoints) }
    {
    }

    size_t count (const juce::XmlElement& element, const char* name)
    {
        const auto found = countFrom (element.getStringAttribute (name));
        ok               = ok && found.has_value ();
        return found.value_or (0);
    }
    int number (const juce::XmlElement& element, const char* name, int lowest, int highest)
    {
        const auto found = count (element, name);
        ok = ok && found >= static_cast<size_t> (lowest) && found <= static_cast<size_t> (highest);
        return ok ? static_cast<int> (found) : lowest;
    }
    /// The index of an endpoint that is listed in the manifest.
    int endpoint (const juce::XmlElement& element)
    {
        const auto index = number (element, "endpoint", 0, maxEndpoints - 1);
        ok               = ok && endpoints.count (index) > 0;
        return index;
    }
    void require (bool condition) { ok = ok && condition; }
    bool isOk () const { return ok; }

private:
    std::set<int> endpoints;
    bool ok { true };
};

/// The indexes of the endpoints listed; nothing if any is missing, out of range or listed twice.
std::optional<std::set<int>> endpointIndexes (const juce::ValueTree& endpoints)
{
    std::set<int> indexes;
    for (const auto& endpoint : endpoints)
    {
        const auto index = countFrom (endpoint["endpointIndex"].toString ());
        if (!index || *index >= static_cast<size_t> (maxEndpoints)
            || !indexes.insert (static_cast<int> (*index)).second)
            return std::nullopt;
    }
    return indexes;
}

/// Reads the order of the packets; false unless it takes every packet of every stream.
bool readOrder (const juce::String& text, SavedCapture& saved)
{
    std::vector<size_t> taken (saved.streams.size (), 0);
    for (const auto& run : juce::StringArray::fromTokens (text, " ", {}))
    {
        if (run.isEmpty ())
            continue;
        const auto stream     = countFrom (run.upToFirstOccurrenceOf (":", false, false));
        const auto numPackets = countFrom (run.fromFirstOccurrenceOf (":", false, false));
        if (!stream || !numPackets || *stream >= taken.size ()
            || *numPackets > saved.streams[*stream].packets.size () - taken[*stream])
            return false;
        taken[*stream] += *numPackets;
        saved.order.push_back ({ *stream, *numPackets });
    }
    for (size_t i = 0; i < taken.size (); ++i)
        if (taken[i] != saved.streams[i].packets.size ())
            return false;
    return true;
}

/// Reads the marks placed among the packets, and the starting profiles; false if any is not as manifestOf () writes it.
bool readMarks (const juce::XmlElement& manifest, ManifestReader& from, SavedCapture& saved)
{
    size_t numPackets = 0;
    for (const auto& stream : saved.streams)
        numPackets += stream.packets.size ();

    const auto elementsOf = [&manifest, &from] (const char* list, const char* tag, bool required = true)
    {
        std::vector<const juce::XmlElement*> elements;
        const auto* parent = manifest.getChildByName (list);
        from.require (parent != nullptr || !required);
        if (parent != nullptr)
            for (const auto* element : parent->getChildWithTagNameIterator (tag))
                elements.push_back (element);
        return elements;
    };
    // both kinds are in capture order
    const auto placeOf = [&] (const juce::XmlElement& element, const auto& marksSoFar)
    {
        const auto place = from.count (element, "packetsBefore");
        from.require (place <= numPackets && (marksSoFar.empty () || place >= marksSoFar.back ().packetsBefore));
        return place;
    };

    for (const auto* element : elementsOf ("Gaps", "Gap"))
        saved.gaps.push_back ({ from.endpoint (*element), placeOf (*element, saved.gaps) });
    // the first files of this version were saved without these
    for (const auto* element : elementsOf ("ForgottenProfiles", "Forgotten", false))
        saved.forgottenProfiles.push_back (
            { from.endpoint (*element), from.number (*element, "firstGroup", 0, 15),
              from.number (*element, "numGroups", 1, 16),
              placeOf (*element, saved.forgottenProfiles) });
    for (const auto* element : elementsOf ("StartingProfiles", "Profile"))
    {
        const auto id = ProfileId::fromHex (element->getStringAttribute ("id"));
        from.require (id.has_value ());
        EnabledProfile profile;
        profile.id         = id.value_or (ProfileId {});
        profile.address    = from.number (*element, "address", 0, 0x7F);
        profile.group      = from.number (*element, "group", 0, 15);
        profile.channels   = from.number (*element, "channels", 0, 0x3FFF);
        profile.firstGroup = from.number (*element, "firstGroup", 0, 15);
        profile.numGroups  = from.number (*element, "numGroups", 1, 16);
        profile.foundOn    = from.number (*element, "foundOn", 0, 1) == 1;
        saved.startingProfiles.push_back ({ from.endpoint (*element), profile });
    }
    return from.isOk ();
}

std::optional<juce::MemoryBlock> entryOf (juce::ZipFile& zip, const juce::String& name)
{
    const auto index = zip.getIndexOfFileName (name);
    if (index < 0)
        return std::nullopt;
    const std::unique_ptr<juce::InputStream> in { zip.createStreamForEntry (index) };
    if (in == nullptr)
        return std::nullopt;
    juce::MemoryBlock content;
    in->readIntoMemoryBlock (content);
    return content;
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

    // written elsewhere first, so it is only ever seen at the destination complete; deleted if it isn't moved there
    const StagingFolder staging { file };
    const juce::TemporaryFile partial { file, staging.folder ().getChildFile ("." + file.getFileName () + ".saving-"
                                                                              + juce::Uuid ().toString ()) };
    if (const auto result = writeWhole (partial.getFile (), zip); result.failed ())
        return result;
    if (!partial.overwriteTargetFileWithTemporary ())
        return juce::Result::fail ("Couldn't create " + file.getFullPathName ());
    return juce::Result::ok ();
}

juce::Result read (const juce::File& file, SavedCapture& saved)
{
    if (!file.existsAsFile ())
        return juce::Result::fail ("The file isn't there any more.");
    juce::ZipFile zip { file };
    const auto manifestText = entryOf (zip, manifestName);
    const auto manifest     = manifestText ? juce::parseXML (manifestText->toString ()) : nullptr;
    if (manifest == nullptr || !manifest->hasTagName ("Capture")
        || manifest->getStringAttribute ("format") != formatName)
        return juce::Result::fail ("It isn't a 10-Pin Scope capture, or it is damaged.");
    const auto version = countFrom (manifest->getStringAttribute ("formatVersion"));
    if (!version)
        return damaged ("it doesn't say which version of the format it is");
    if (*version != static_cast<size_t> (SavedCapture::formatVersion))
        return juce::Result::fail ("It was saved by another version of the app, in a format this one can't read.");

    SavedCapture found;
    const auto* endpoints = manifest->getChildByName ("Endpoints");
    const auto* files     = manifest->getChildByName ("Files");
    const auto* order     = manifest->getChildByName ("Order");
    if (endpoints == nullptr || files == nullptr || order == nullptr)
        return damaged ("part of its manifest is missing");
    found.endpoints    = juce::ValueTree::fromXml (*endpoints);
    const auto indexes = endpointIndexes (found.endpoints);
    if (!indexes)
        return damaged ("its list of endpoints can't be read");

    ManifestReader from { *indexes };
    std::set<std::pair<int, Direction>> streams;
    for (const auto* element : files->getChildWithTagNameIterator ("File"))
    {
        SavedCapture::Stream stream;
        const auto name       = element->getStringAttribute ("name");
        const auto direction  = element->getStringAttribute ("direction");
        const auto numPackets = from.count (*element, "packets");
        stream.endpointIndex  = from.endpoint (*element);
        stream.direction      = direction == directionName (Direction::rx) ? Direction::rx : Direction::tx;
        from.require (direction == directionName (stream.direction));
        from.require (streams.insert ({ stream.endpointIndex, stream.direction }).second);
        if (!from.isOk ())
            return damaged ("its list of packet files can't be read");
        const auto clip = entryOf (zip, name);
        if (!clip)
            return damaged (name + " is missing");
        if (!readClip (*clip, numPackets, stream))
            return damaged (name + " doesn't hold the packets it should");
        found.streams.push_back (std::move (stream));
    }
    if (!readOrder (order->getAllSubText (), found))
        return damaged ("the order of its packets can't be read");
    if (!readMarks (*manifest, from, found))
        return damaged ("its recording gaps or profiles can't be read");

    saved = std::move (found);
    return juce::Result::ok ();
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_SavedCapture.inl"
#include "test/test_ReadSavedCapture.inl"
#endif
