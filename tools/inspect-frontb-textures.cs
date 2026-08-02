using System;
using System.IO;
using System.Reflection;

using GlobalLib.Database;
using GlobalLib.Support.MostWanted.Class;
using GlobalLib.Utils;

public static class InspectFrontBTextures
{
    private const uint TexturePackChunk = 0xB3300000;

    public static unsafe int Main(string[] args)
    {
        if (args.Length < 1 || args.Length > 2)
        {
            Console.Error.WriteLine(
                "usage: InspectFrontBTextures <FrontB.lzc> [korean-slot.dds]");
            return 2;
        }

        byte[] unpacked = JDLZ.Decompress(File.ReadAllBytes(args[0]));
        int offset = 0;
        int packIndex = 0;
        while (offset + 8 <= unpacked.Length)
        {
            uint chunkId = BitConverter.ToUInt32(unpacked, offset);
            uint payloadSize = BitConverter.ToUInt32(unpacked, offset + 4);
            long fullSize64 = 8L + payloadSize;
            if (fullSize64 < 8 || offset + fullSize64 > unpacked.Length)
            {
                Console.Error.WriteLine("invalid chunk at 0x{0:X}", offset);
                return 3;
            }
            int fullSize = (int)fullSize64;
            if (chunkId == TexturePackChunk)
            {
                var database = new MostWanted();
                TPKBlock pack;
                fixed (byte* bytes = unpacked)
                {
                    pack = new TPKBlock(bytes + offset, packIndex, database);
                }
                Console.WriteLine(
                    "pack[{0}] offset=0x{1:X} size={2} name={3} textures={4}",
                    packIndex, offset, fullSize, pack.CollectionName,
                    pack.Textures.Count);
                foreach (var texture in pack.Textures)
                {
                    string name = texture.CollectionName ?? String.Empty;
                    if (name.IndexOf("POLICE", StringComparison.OrdinalIgnoreCase) >= 0 ||
                        name.IndexOf("KOREAN", StringComparison.OrdinalIgnoreCase) >= 0 ||
                        texture.BinKey == 0x508D9F58u ||
                        texture.BinKey == 0x03704F3Du ||
                        texture.BinKey == 0x3058FE37u ||
                        texture.BinKey == 0x43B6310Fu)
                    {
                        Console.WriteLine(
                            "  0x{0:X8} {1} {2}x{3}",
                            texture.BinKey, name,
                            texture.Width, texture.Height);
                        if (texture.BinKey == 0x3058FE37u ||
                            texture.BinKey == 0x8137D988u ||
                            texture.BinKey == 0x03704F3Du ||
                            texture.BinKey == 0x508D9F58u)
                        {
                            foreach (PropertyInfo property in
                                     texture.GetType().GetProperties())
                            {
                                if (!property.CanRead ||
                                    property.GetIndexParameters().Length != 0)
                                {
                                    continue;
                                }
                                object value;
                                try { value = property.GetValue(texture, null); }
                                catch { continue; }
                                if (value == null ||
                                    value is string ||
                                    value.GetType().IsPrimitive ||
                                    value.GetType().IsEnum)
                                {
                                    Console.WriteLine(
                                        "    {0}={1}", property.Name, value);
                                }
                            }
                        }
                        if (args.Length == 2 &&
                            (texture.BinKey == 0x8137D988u ||
                             texture.BinKey == 0x3058FE37u ||
                             texture.BinKey == 0x03704F3Du ||
                             texture.BinKey == 0x508D9F58u))
                        {
                            File.WriteAllBytes(
                                args[1] + "." +
                                    texture.BinKey.ToString("X8") + ".dds",
                                texture.GetDDSArray());
                        }
                    }
                }
                ++packIndex;
            }
            offset += fullSize;
        }
        return 0;
    }
}
