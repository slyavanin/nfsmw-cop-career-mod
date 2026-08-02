using System;
using System.IO;

using GlobalLib.Database;
using GlobalLib.Reflection.Enum;
using GlobalLib.Support.MostWanted.Class;
using GlobalLib.Utils;

// Reproducible builder for the standalone frontend texture resource consumed
// by CopPlayerAlly. A .bin output is the raw TPK form accepted by the game's
// global texture loader; any other extension produces a JDLZ-wrapped archive.
// Compile this against NFSTools GlobalLib 4.2.2.
public static class BuildPoliceCareerIconLzc
{
    private const string TexturePackName = "COPPLAYERALLY";
    private const string TextureName = "MAIN_ICON_POLICE_CAREER";
    private const int DdsFlagsOffset = 0x08;
    private const int DdsLinearSizeOffset = 0x14;
    private const int DdsMipMapCountOffset = 0x1C;
    private const int DdsCapsOffset = 0x6C;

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
        WriteUInt32(
            dds, DdsFlagsOffset,
            ReadUInt32(dds, DdsFlagsOffset) | 0x00020000u);
        WriteUInt32(dds, DdsLinearSizeOffset, 4096u);
        WriteUInt32(dds, DdsMipMapCountOffset, 1u);
        WriteUInt32(
            dds, DdsCapsOffset,
            ReadUInt32(dds, DdsCapsOffset) | 0x00400008u);
        File.WriteAllBytes(outputPath, dds);
        return true;
    }

    public static unsafe int Main(string[] args)
    {
        if (args.Length != 2)
        {
            Console.Error.WriteLine(
                "usage: BuildPoliceCareerIconLzc <icon.dds> <output.bin|output.lzc>");
            return 2;
        }

        var database = new MostWanted();
        var texturePack = new TPKBlock
        {
            Database = database,
            CollectionName = TexturePackName,
            Index = -1,
        };
        database.TPKBlocks.Collections.Add(texturePack);

        string error;
        string normalizedDds = Path.GetTempFileName();
        try
        {
            if (!NormalizeDds(args[0], normalizedDds, out error) ||
                !texturePack.TryAddTexture(
                    TextureName, normalizedDds, out error))
            {
                Console.Error.WriteLine("texture import failed: " + error);
                return 3;
            }
        }
        finally
        {
            File.Delete(normalizedDds);
        }

        byte[] unpacked = texturePack.Assemble();
        bool writeRaw = string.Equals(
            Path.GetExtension(args[1]), ".bin",
            StringComparison.OrdinalIgnoreCase);
        byte[] packed = writeRaw ? unpacked : JDLZ.Compress(unpacked);
        if (!writeRaw &&
            (packed.Length < 0x10 ||
             BitConverter.ToUInt32(packed, 8) != unpacked.Length ||
             BitConverter.ToUInt32(packed, 12) != packed.Length))
        {
            Console.Error.WriteLine("JDLZ verification failed");
            return 4;
        }

        byte[] roundTrip = writeRaw ? packed : JDLZ.Decompress(packed);
        var verifyDatabase = new MostWanted();
        fixed (byte* data = roundTrip)
        {
            var verifyPack = new TPKBlock(data, -1, verifyDatabase);
            var verifyTexture = verifyPack.FindTexture(
                texturePack.Textures[0].BinKey,
                eKeyType.BINKEY);
            if (verifyTexture == null ||
                verifyTexture.CollectionName != TextureName ||
                verifyTexture.Width != 64 ||
                verifyTexture.Height != 64 ||
                verifyTexture.Mipmaps != 1)
            {
                Console.Error.WriteLine(
                    "assembled TPK failed texture round-trip validation");
                return 5;
            }
        }

        File.WriteAllBytes(args[1], packed);
        Console.WriteLine(
            "texture={0} hash=0x{1:X8} pack={2} unpacked={3} output={4} mode={5}",
            TextureName,
            texturePack.Textures[0].BinKey,
            TexturePackName,
            unpacked.Length,
            packed.Length,
            writeRaw ? "raw-tpk" : "jdlz");
        return 0;
    }
}
