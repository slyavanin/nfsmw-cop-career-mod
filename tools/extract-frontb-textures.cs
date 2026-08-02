using System;
using System.IO;

using GlobalLib.Database;
using GlobalLib.Support.MostWanted.Class;
using GlobalLib.Utils;

// Extracts the stock FrontB texture packs for the native FNG editor Preview.
// This is read-only: the source LZC is never rewritten.
public static class ExtractFrontBTextures
{
    private const uint TexturePackChunk = 0xB3300000;

    private static string SafeName(string name)
    {
        foreach (char value in Path.GetInvalidFileNameChars())
            name = name.Replace(value, '_');
        return name;
    }

    public static unsafe int Main(string[] args)
    {
        if (args.Length != 2)
        {
            Console.Error.WriteLine(
                "usage: ExtractFrontBTextures <FrontB.lzc> <output-dir>");
            return 2;
        }
        byte[] unpacked = JDLZ.Decompress(File.ReadAllBytes(args[0]));
        Directory.CreateDirectory(args[1]);
        int extracted = 0;
        int packIndex = 0;
        for (int offset = 0; offset + 8 <= unpacked.Length;)
        {
            uint chunkId = BitConverter.ToUInt32(unpacked, offset);
            int payload = checked((int)BitConverter.ToUInt32(unpacked, offset + 4));
            int full = checked(payload + 8);
            if (full < 8 || offset + full > unpacked.Length) return 3;
            if (chunkId == TexturePackChunk)
            {
                var database = new MostWanted();
                TPKBlock pack;
                fixed (byte* bytes = unpacked)
                    pack = new TPKBlock(bytes + offset, packIndex, database);
                foreach (var texture in pack.Textures)
                {
                    string name = texture.CollectionName ?? String.Empty;
                    string file = String.Format(
                        "{0:X8}_{1}.dds", texture.BinKey,
                        SafeName(String.IsNullOrEmpty(name) ? "unnamed" : name));
                    File.WriteAllBytes(
                        Path.Combine(args[1], file), texture.GetDDSArray());
                    ++extracted;
                }
                ++packIndex;
            }
            offset += full;
        }
        Console.WriteLine("extracted {0} textures to {1}", extracted, args[1]);
        return 0;
    }
}
