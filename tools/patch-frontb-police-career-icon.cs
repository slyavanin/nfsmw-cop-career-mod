using System;
using System.IO;

using GlobalLib.Database;
using GlobalLib.Reflection.Enum;
using GlobalLib.Support.MostWanted.Class;
using GlobalLib.Utils;

// Replaces an existing, locale-inaccessible texture in FrontB with the Police
// Career icon. speed.exe builds a fixed BINKEY lookup table for this pack;
// appending a new, otherwise valid TPK entry does not extend that live index.
public static class PatchFrontBPoliceCareerIcon
{
    private const uint TexturePackChunk = 0xB3300000;
    private const string TexturePackName = "FRONTEND";
    private const string TextureName = "LANGSELECT_ICON_KOREAN";
    private const uint TextureHash = 0x8137D988;
    private const int DdsFlagsOffset = 0x08;
    private const int DdsLinearSizeOffset = 0x14;
    private const int DdsMipMapCountOffset = 0x1C;
    private const int DdsCapsOffset = 0x6C;
    private const uint DdsdMipMapCount = 0x00020000;
    private const uint DdsCapsComplex = 0x00000008;
    private const uint DdsCapsMipMap = 0x00400000;

    private static uint ReadUInt32(byte[] data, int offset)
    {
        return BitConverter.ToUInt32(data, offset);
    }

    private static void WriteUInt32(byte[] data, int offset, uint value)
    {
        byte[] bytes = BitConverter.GetBytes(value);
        Buffer.BlockCopy(bytes, 0, data, offset, bytes.Length);
    }

    private static bool NormalizeDds(
        string inputPath, string outputPath, out string error)
    {
        error = null;
        byte[] dds = File.ReadAllBytes(inputPath);
        if (dds.Length < 128 ||
            ReadUInt32(dds, 0) != 0x20534444u ||
            ReadUInt32(dds, 0x0C) != 64u ||
            ReadUInt32(dds, 0x10) != 64u ||
            ReadUInt32(dds, 0x54) != 0x33545844u)
        {
            error = "Police Career DDS must be a 64x64 DXT3 texture";
            return false;
        }

        // GlobalLib copies the DDS mip count into the TPK texture descriptor.
        // The source encoder writes zero for a single-level texture; speed.exe
        // treats that descriptor as having no drawable surfaces. Match stock
        // FrontB icons explicitly: one mip level, a 4096-byte DXT3 surface,
        // and the corresponding DDS flags/caps.
        WriteUInt32(
            dds, DdsFlagsOffset,
            ReadUInt32(dds, DdsFlagsOffset) | DdsdMipMapCount);
        WriteUInt32(dds, DdsLinearSizeOffset, 4096u);
        WriteUInt32(dds, DdsMipMapCountOffset, 1u);
        WriteUInt32(
            dds, DdsCapsOffset,
            ReadUInt32(dds, DdsCapsOffset) |
                DdsCapsComplex | DdsCapsMipMap);
        File.WriteAllBytes(outputPath, dds);
        return true;
    }

    private static byte[] Join(
        byte[] source, int oldOffset, int oldLength, byte[] replacement)
    {
        var result = new byte[source.Length - oldLength + replacement.Length];
        Buffer.BlockCopy(source, 0, result, 0, oldOffset);
        Buffer.BlockCopy(
            replacement, 0, result, oldOffset, replacement.Length);
        Buffer.BlockCopy(
            source, oldOffset + oldLength,
            result, oldOffset + replacement.Length,
            source.Length - oldOffset - oldLength);
        return result;
    }

    private static unsafe bool TryPatch(
        byte[] unpacked, string ddsPath, out byte[] patched,
        out string error)
    {
        patched = null;
        error = null;
        var database = new MostWanted();

        int offset = 0;
        while (offset + 8 <= unpacked.Length)
        {
            uint chunkId = ReadUInt32(unpacked, offset);
            uint payloadSize = ReadUInt32(unpacked, offset + 4);
            long fullSize64 = 8L + payloadSize;
            if (fullSize64 < 8 || offset + fullSize64 > unpacked.Length)
            {
                error = String.Format(
                    "invalid top-level chunk at 0x{0:X}", offset);
                return false;
            }

            int fullSize = (int)fullSize64;
            if (chunkId == TexturePackChunk)
            {
                TPKBlock pack;
                fixed (byte* bytes = unpacked)
                {
                    pack = new TPKBlock(bytes + offset, -1, database);
                }
                if (String.Equals(
                        pack.CollectionName, TexturePackName,
                        StringComparison.OrdinalIgnoreCase))
                {
                    string importError;
                    var existing = pack.FindTexture(
                        TextureHash, eKeyType.BINKEY);
                    if (existing == null)
                    {
                        error = "registered Korean texture slot not found";
                        return false;
                    }
                    bool imported = pack.TryReplaceTexture(
                        TextureHash, eKeyType.BINKEY,
                        ddsPath, out importError);
                    if (!imported)
                    {
                        error = "texture import failed: " + importError;
                        return false;
                    }

                    byte[] assembled = pack.Assemble();
                    patched = Join(
                        unpacked, offset, fullSize, assembled);
                    return true;
                }
            }
            offset += fullSize;
        }

        error = "primary FRONTEND TPK not found";
        return false;
    }

    private static unsafe bool Verify(byte[] unpacked, out string error)
    {
        error = null;
        var database = new MostWanted();
        int offset = 0;
        while (offset + 8 <= unpacked.Length)
        {
            uint payloadSize = ReadUInt32(unpacked, offset + 4);
            long fullSize64 = 8L + payloadSize;
            if (fullSize64 < 8 || offset + fullSize64 > unpacked.Length)
            {
                error = "patched archive has an invalid chunk table";
                return false;
            }
            int fullSize = (int)fullSize64;
            if (ReadUInt32(unpacked, offset) == TexturePackChunk)
            {
                TPKBlock pack;
                fixed (byte* bytes = unpacked)
                {
                    pack = new TPKBlock(bytes + offset, -1, database);
                }
                if (String.Equals(
                        pack.CollectionName, TexturePackName,
                        StringComparison.OrdinalIgnoreCase))
                {
                    var texture = pack.FindTexture(
                        TextureHash, eKeyType.BINKEY);
                    byte[] dds = texture == null
                        ? null
                        : texture.GetDDSArray();
                    if (texture == null ||
                        texture.CollectionName != TextureName ||
                        texture.Width != 64 || texture.Height != 64 ||
                        dds == null || dds.Length < 128 ||
                        ReadUInt32(dds, DdsMipMapCountOffset) != 1u)
                    {
                        error = "Police Career replacement texture validation failed";
                        return false;
                    }
                    return true;
                }
            }
            offset += fullSize;
        }
        error = "patched FRONTEND TPK not found";
        return false;
    }

    public static int Main(string[] args)
    {
        if (args.Length != 3)
        {
            Console.Error.WriteLine(
                "usage: PatchFrontBPoliceCareerIcon " +
                "<FrontB.lzc> <icon.dds> <output.lzc>");
            return 2;
        }

        byte[] packed = File.ReadAllBytes(args[0]);
        byte[] unpacked = JDLZ.Decompress(packed);
        byte[] patched;
        string error;
        string normalizedDds = Path.GetTempFileName();
        try
        {
            if (!NormalizeDds(args[1], normalizedDds, out error) ||
                !TryPatch(
                    unpacked, normalizedDds,
                    out patched, out error))
            {
                Console.Error.WriteLine(error);
                return 3;
            }
        }
        finally
        {
            File.Delete(normalizedDds);
        }
        if (!Verify(patched, out error))
        {
            Console.Error.WriteLine(error);
            return 4;
        }

        byte[] output = JDLZ.Compress(patched);
        byte[] roundTrip = JDLZ.Decompress(output);
        if (roundTrip.Length != patched.Length)
        {
            Console.Error.WriteLine("JDLZ round-trip length mismatch");
            return 5;
        }
        for (int i = 0; i < patched.Length; ++i)
        {
            if (roundTrip[i] != patched[i])
            {
                Console.Error.WriteLine(
                    "JDLZ round-trip data mismatch at 0x{0:X}", i);
                return 6;
            }
        }
        if (!Verify(roundTrip, out error))
        {
            Console.Error.WriteLine(error);
            return 7;
        }

        File.WriteAllBytes(args[2], output);
        Console.WriteLine(
            "texture={0} hash=0x{1:X8} pack={2} unpacked={3} packed={4}",
            TextureName, TextureHash, TexturePackName,
            patched.Length, output.Length);
        return 0;
    }
}
