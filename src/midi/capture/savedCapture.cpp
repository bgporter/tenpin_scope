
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
constexpr auto manifestName = "manifest.json";
constexpr auto formatName   = "10-Pin Scope capture";
constexpr int maxDeltaTicks = 0xFFFFF;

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

juce::Result writeStream (const SavedCapture::Stream& stream, const juce::File& file)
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
    return writeWhole (file, out);
}

/// Writes every file into \c directory, which exists and is empty; the manifest goes last.
juce::Result writeFiles (const SavedCapture& saved, const juce::File& directory)
{
    juce::Array<juce::var> files;
    for (const auto& stream : saved.streams)
    {
        const auto direction = directionName (stream.direction);
        const auto name      = "endpoint-" + juce::String (stream.endpointIndex) + "-" + direction + ".midi2";
        if (const auto result = writeStream (stream, directory.getChildFile (name)); result.failed ())
            return result;

        auto* entry = new juce::DynamicObject ();
        entry->setProperty ("file", name);
        entry->setProperty ("endpoint", stream.endpointIndex);
        entry->setProperty ("name", juce::String::fromUTF8 (stream.endpointName.c_str ()));
        entry->setProperty ("direction", direction);
        files.add (entry);
    }

    auto* manifest = new juce::DynamicObject ();
    manifest->setProperty ("format", formatName);
    manifest->setProperty ("formatVersion", SavedCapture::formatVersion);
    manifest->setProperty ("files", files);

    juce::MemoryOutputStream out;
    out << juce::JSON::toString (juce::var (manifest));
    return writeWhole (directory.getChildFile (manifestName), out);
}

/// True for a directory that may be replaced: empty, or a saved capture with nothing added to it.
bool isReplaceable (const juce::File& directory)
{
    const auto manifest = juce::JSON::parse (directory.getChildFile (manifestName));
    juce::StringArray ours { ".DS_Store" };
    if (manifest["format"].toString () == formatName)
    {
        ours.add (manifestName);
        if (const auto* files = manifest["files"].getArray ())
            for (const auto& entry : *files)
                ours.add (entry["file"].toString ());
    }

    for (const auto& child : directory.findChildFiles (juce::File::findFilesAndDirectories, false))
        if (child.isDirectory () || !ours.contains (child.getFileName ()))
            return false;
    return directory.isDirectory ();
}
} // namespace

SavedCapture snapshotOf (const Capture& capture)
{
    const auto& log = capture.log;
    std::map<std::pair<int, Direction>, std::vector<Packet>> streams;
    double zero = 0.0;
    for (auto seq = log.firstSequence (); seq < log.endSequence (); ++seq)
    {
        if (log.kind (seq) != RecordKind::packet)
            continue;
        const auto packet = log.packet (seq);
        // the capture clock starts at zero, but a packet that arrived before the first one recorded is before it
        zero = std::min (zero, packet.timestamp);
        streams[{ packet.endpointIndex, packet.direction }].push_back (packet);
    }

    SavedCapture saved;
    for (auto& [key, packets] : streams)
    {
        for (auto& packet : packets)
            packet.timestamp -= zero;
        saved.streams.push_back (
            { key.first, std::string (capture.endpointName (key.first)), key.second, std::move (packets) });
    }
    return saved;
}

juce::Result write (const SavedCapture& saved, const juce::File& directory)
{
    const bool replacing = directory.exists ();
    if (replacing && !isReplaceable (directory))
        return juce::Result::fail (directory.getFullPathName ()
                                   + " already exists and holds more than a saved capture.");

    // built beside the destination, so it is only ever seen there complete
    const auto partial = directory.getSiblingFile ("." + directory.getFileName () + ".saving-"
                                                   + juce::Uuid ().toString ());
    if (const auto result = partial.createDirectory (); result.failed ())
        return result;

    auto result = writeFiles (saved, partial);
    if (result.wasOk ())
    {
        const auto old = directory.getSiblingFile (partial.getFileName () + "-old");
        if (replacing && !directory.moveFileTo (old))
            result = juce::Result::fail ("Couldn't replace " + directory.getFullPathName ());
        else if (!partial.moveFileTo (directory))
        {
            result = juce::Result::fail ("Couldn't create " + directory.getFullPathName ());
            if (replacing)
                old.moveFileTo (directory);
        }
        else if (replacing)
            old.deleteRecursively ();
    }

    if (result.failed ())
        partial.deleteRecursively ();
    return result;
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_SavedCapture.inl"
#endif
