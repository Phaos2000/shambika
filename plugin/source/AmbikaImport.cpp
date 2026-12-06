// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

#include "AmbikaImport.h"

#include "PluginParameters.h"

namespace ambika_plugin::ambika_format
{
    namespace
    {
        size_t expectedSize (int type)
        {
            switch (type)
            {
                case kPatch: return kPatchSize;
                case kSequence: return kSequenceSize;
                case kMulti: return kMultiSize;
                case kPart: return kPartSize;
                default: return 0;
            }
        }

        uint32_t readLE32 (const uint8_t* p)
        {
            return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24);
        }

        juce::Result parseRiff (const uint8_t* d, size_t size, Bundle& out)
        {
            if (size < 12 || memcmp (d + 8, "MBKS", 4) != 0)
                return juce::Result::fail ("not an Ambika file (expected RIFF MBKS)");
            if (readLE32 (d + 4) != size - 8)
                return juce::Result::fail ("Invalid RIFF length");
            size_t i = 12;
            while (i + 8 <= size)
            {
                const auto chunkSize = (size_t) readLE32 (d + i + 4);
                if (chunkSize > size - i - 8)
                    return juce::Result::fail ("Truncated Ambika RIFF chunk");
                const auto* body = d + i + 8;
                if (memcmp (d + i, "name", 4) == 0)
                {
                    juce::String name;
                    for (size_t c = 0; c < chunkSize && body[c] != 0; ++c)
                        name += (body[c] >= 32 && body[c] < 127) ? (juce::juce_wchar) body[c] : (juce::juce_wchar) ' ';
                    out.name = name.trim();
                }
                else if (memcmp (d + i, "obj ", 4) == 0)
                {
                    if (chunkSize < 4 || expectedSize (body[0] - 1) == 0
                        || chunkSize - 4 != expectedSize (body[0] - 1))
                        return juce::Result::fail ("Invalid Ambika object size or type");
                    Object object;
                    object.type = body[0] - 1;
                    object.alias = body[1];
                    object.data.assign (body + 4, body + chunkSize);
                    out.objects.push_back (std::move (object));
                }
                i += 8 + chunkSize;
            }
            return i == size ? juce::Result::ok() : juce::Result::fail ("Truncated RIFF header");
        }

        juce::Result parseSysEx (const uint8_t* d, size_t size, Bundle& out)
        {
            static const uint8_t header[] = { 0xf0, 0x00, 0x21, 0x02, 0x00, 0x04 };
            int messages = 0, bad = 0;
            for (size_t i = 0; i < size; ++i)
            {
                if (d[i] != 0xf0)
                    continue;
                size_t end = i + 1;
                while (end < size && d[end] != 0xf7)
                    ++end;
                if (end >= size)
                    return juce::Result::fail ("Unterminated SysEx message");
                const size_t length = end - i + 1;
                if (length >= sizeof (header) && memcmp (d + i, header, sizeof (header)) == 0)
                {
                    if (length < 9)
                        return juce::Result::fail ("Truncated Ambika SysEx command");
                    const int command = d[i + 6];
                    const int argument = d[i + 7];
                    const int type = command - 1;
                    const size_t objectSize = expectedSize (type);
                    // Nibbles for the data and the checksum, then F7.
                    if (command >= 1 && command <= 5)
                    {
                        if (objectSize == 0 || length != 8 + (objectSize + 1) * 2 + 1)
                            return juce::Result::fail ("Invalid Ambika SysEx length");
                        for (size_t p = i + 8; p < end; ++p)
                            if (d[p] > 15)
                                return juce::Result::fail ("Invalid Ambika SysEx nibble");
                        Object object;
                        object.type = type;
                        object.alias = argument;
                        uint8_t checksum = 0;
                        for (size_t b = 0; b < objectSize; ++b)
                        {
                            const auto byte = (uint8_t) (((d[i + 8 + b * 2] & 0x0f) << 4) | (d[i + 9 + b * 2] & 0x0f));
                            object.data.push_back (byte);
                            checksum = (uint8_t) (checksum + byte);
                        }
                        const auto expected = (uint8_t) (((d[i + 8 + objectSize * 2] & 0x0f) << 4)
                                                         | (d[i + 9 + objectSize * 2] & 0x0f));
                        if (expected == checksum)
                        {
                            out.objects.push_back (std::move (object));
                            ++messages;
                        }
                        else
                            ++bad;
                    }
                }
                i = end;
            }
            if (bad > 0)
                return juce::Result::fail ("the SysEx data failed its checksum");
            if (messages == 0)
                return juce::Result::fail ("no Ambika patch, part or multi dump found");
            return juce::Result::ok();
        }
    }

    const Object* Bundle::find (int type, int alias) const
    {
        for (const auto& o : objects)
            if (o.type == type && o.alias == alias)
                return &o;
        return nullptr;
    }

    bool Bundle::isMulti() const
    {
        for (const auto& o : objects)
            if (o.type == kMulti)
                return true;
        return false;
    }

    bool Bundle::hasPatch() const
    {
        for (const auto& o : objects)
            if (o.type == kPatch)
                return true;
        return false;
    }

    juce::Result parse (const juce::MemoryBlock& block, const juce::String& fallbackName, Bundle& out)
    {
        out = {};
        const auto* d = static_cast<const uint8_t*> (block.getData());
        const auto size = block.getSize();
        juce::Result result = juce::Result::fail ("empty file");
        if (size >= 4 && memcmp (d, "RIFF", 4) == 0)
            result = parseRiff (d, size, out);
        else if (size >= 1 && d[0] == 0xf0)
            result = parseSysEx (d, size, out);
        else if (size > 0)
            result = juce::Result::fail ("not an Ambika file or SysEx dump");
        if (result.wasOk() && out.objects.empty())
            result = juce::Result::fail ("the file contains no Ambika data Shambika can read");
        if (out.name.isEmpty())
            out.name = fallbackName;
        return result;
    }

    juce::Result readFileCapped (const juce::File& file, juce::MemoryBlock& out)
    {
        out.reset();
        juce::FileInputStream in (file);
        if (in.failedToOpen())
            return juce::Result::fail ("could not read " + file.getFileName());
        const auto tooBig = juce::Result::fail (file.getFileName() + " is larger than 1 MB");
        if (in.getTotalLength() > kMaxFileBytes)
            return tooBig;
        juce::int64 read = 0;
        {
            juce::MemoryOutputStream sink (out, false);
            // One byte more than the cap catches a file that grew after the
            // size check.
            read = sink.writeFromInputStream (in, kMaxFileBytes + 1);
        }
        if (read > kMaxFileBytes)
        {
            out.reset();
            return tooBig;
        }
        return juce::Result::ok();
    }

    juce::Result readTextFileCapped (const juce::File& file, juce::String& out)
    {
        out.clear();
        juce::MemoryBlock bytes;
        const auto result = readFileCapped (file, bytes);
        if (result.wasOk())
            out = juce::String::createStringFromData (bytes.getData(), (int) bytes.getSize());
        return result;
    }

    juce::Result parseFile (const juce::File& file, Bundle& out)
    {
        juce::MemoryBlock data;
        if (const auto read = readFileCapped (file, data); read.failed())
            return read;
        return parse (data, file.getFileNameWithoutExtension(), out);
    }

    std::vector<int> toEngineValues (const uint8_t* patch, const uint8_t* part, bool yam)
    {
        using namespace ambika::plugin;
        std::vector<int> values;
        for (int i = 0; i < NumParameters(); ++i)
        {
            const auto& info = GetParameter (i);
            int value = info.default_value;
            if (info.target == TARGET_PATCH && patch != nullptr && info.address < kPatchSize)
            {
                // YAM hardware replaces stock 1,2,3 and appends 38..42.
                // Preserve stock files and legacy native Shambika parameter numbers.
                if (info.address == kPatchYamVelocity || info.address == kPatchYamTracking)
                    value = ! yam ? 0 : (int) (int8_t) patch[info.address == kPatchYamVelocity ? 104 : 105];
                else if (yam && (info.address == 0 || info.address == 4))
                {
                    const uint8_t shape = patch[info.address];
                    constexpr int map[] = { 1, 41, 42, 43, 44 }; // 38 old saw, 39 QPWM, 40 FMFB, 41 CSAW, 42 vowel2
                    value = shape == 1 ? 39 : shape == 2 ? 38 : shape == 3 ? 40
                          : shape >= 38 && shape <= 42 ? map[shape - 38]
                          : shape <= 37 ? shape : 0;
                }
                else
                {
                    const uint8_t byte = patch[info.address];
                    value = info.min_value < 0 ? (int) (int8_t) byte : (int) byte;
                }
            }
            else if (info.target == TARGET_PART && part != nullptr)
            {
                // PartData (controller/part.h): volume, octave, tuning, spread,
                // raga, legato, portamento, ... , polyphony mode at 15.
                switch (info.address)
                {
                    case PART_VOLUME: value = part[0]; break;
                    case PART_OCTAVE: value = (int8_t) part[1]; break;
                    case PART_TUNING: value = (int8_t) part[2]; break;
                    case PART_SPREAD: value = part[3]; break;
                    case PART_RAGA: value = part[4]; break;
                    case PART_LEGATO: value = part[5]; break;
                    case PART_PORTAMENTO: value = part[6]; break;
                    case PART_POLYPHONY_MODE:
                        // MONO, POLY, UNISON_2X, CYCLIC; CHAIN (4) has no
                        // meaning in a plug-in: poly.
                        value = part[15] <= 3 ? part[15] : 1;
                        break;
                    case PART_ARP_MODE: value = part[7]; break;
                    case PART_ARP_DIRECTION: value = part[8]; break;
                    case PART_ARP_OCTAVE: value = part[9]; break;
                    case PART_ARP_PATTERN: value = part[10]; break;
                    case PART_ARP_DIVIDER: value = part[11]; break;
                    default:
                    {
                        // Sequence lengths at 12..14 (1..32; steps
                        // 17-32 read the next sequence's memory, as in the engine),
                        // then sequence_data: 16 steps of sequence 1, 16 of
                        // sequence 2, and 16 pattern steps of two bytes each,
                        // (note | 0x80 if gate), (velocity | 0x80 if tie).
                        const int a = (int) info.address;
                        if (a >= PART_SEQUENCE_LENGTH && a < PART_SEQUENCE_LENGTH + 3)
                            value = part[12 + a - PART_SEQUENCE_LENGTH];
                        else if (a >= PART_SEQ1_STEP && a < PART_SEQ2_STEP + kNumSteps)
                            value = part[16 + a - PART_SEQ1_STEP];
                        else if (a >= PART_PATTERN_NOTE && a < PART_FIELD_LAST)
                        {
                            const int block = (a - PART_PATTERN_NOTE) / kNumSteps;
                            const int step = (a - PART_PATTERN_NOTE) % kNumSteps;
                            const uint8_t noteByte = part[48 + step * 2], velocityByte = part[49 + step * 2];
                            switch (block)
                            {
                                case 0: value = noteByte & 0x7f; break;
                                case 1: value = velocityByte & 0x7f; break;
                                case 2: value = (noteByte & 0x80) ? 1 : 0; break;
                                default: value = (velocityByte & 0x80) ? 1 : 0; break;
                            }
                        }
                        break;  // Pan: not in Ambika parts.
                    }
                }
            }
            values.push_back (juce::jlimit<int> (info.min_value, info.max_value, value));
        }
        return values;
    }

    std::array<uint8_t, kPartSize> sequenceAsPart (const uint8_t* sequence, const uint8_t* part)
    {
        // A sequence object is PartData from byte 8 (arpeggiator direction)
        // to the end of the step data; the rest comes from the part, if any.
        std::array<uint8_t, kPartSize> data {};
        if (part != nullptr)
            std::copy (part, part + kPartSize, data.begin());
        std::copy (sequence, sequence + kSequenceSize, data.begin() + 8);
        return data;
    }

    bool isSequenceField (int target, int address, bool withMode)
    {
        using namespace ambika::plugin;
        // The hardware's sequence object is part bytes 8 to 80, so it also
        // carries the polyphony mode at byte 15.
        return target == TARGET_PART
               && ((withMode && address == PART_ARP_MODE)
                   || address == PART_POLYPHONY_MODE
                   || (address >= PART_ARP_DIRECTION && address < PART_FIELD_LAST));
    }
}
