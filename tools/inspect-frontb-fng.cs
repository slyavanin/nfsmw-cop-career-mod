using System;
using System.IO;
using System.Text;

using GlobalLib.Utils;
using GlobalLib.Utils.EA;

// Dumps the native object/string table of one FNG from FrontB. This is a
// reverse-engineering aid only; it never rewrites the archive.
public static class InspectFrontBFng
{
    private const uint FEngFiles = 0x00030203u;
    private const uint FngCompress = 0x00030210u;

    private static string ReadAscii(byte[] data, int offset)
    {
        var value = new StringBuilder();
        for (int i = offset; i < data.Length && data[i] != 0; ++i)
        {
            byte b = data[i];
            if (b < 0x20 || b > 0x7E) return String.Empty;
            value.Append((char)b);
        }
        return value.ToString();
    }

    public static int Main(string[] args)
    {
        if (args.Length < 2 || args.Length > 3)
        {
            Console.Error.WriteLine(
                "usage: InspectFrontBFng <FrontB.lzc> <FNG-name> [output.fng]");
            return 2;
        }
        byte[] unpacked = JDLZ.Decompress(File.ReadAllBytes(args[0]));
        for (int offset = 0; offset + 8 <= unpacked.Length;)
        {
            uint id = BitConverter.ToUInt32(unpacked, offset);
            int payload = checked((int)BitConverter.ToUInt32(unpacked, offset + 4));
            int full = checked(payload + 8);
            if (full < 8 || offset + full > unpacked.Length) return 3;
            if (id == FEngFiles || id == FngCompress)
            {
                byte[] chunk = new byte[full];
                Buffer.BlockCopy(unpacked, offset, chunk, 0, full);
                byte[] data = SAT.Decompress(chunk);
                string name = data.Length > 0x30
                    ? ReadAscii(data, 0x30)
                    : String.Empty;
                if (name.EndsWith(".fng", StringComparison.OrdinalIgnoreCase))
                    name = name.Substring(0, name.Length - 4);
                if (String.Equals(name, args[1], StringComparison.OrdinalIgnoreCase))
                {
                    Console.WriteLine(
                        "{0} offset=0x{1:X} packed={2} unpacked={3}",
                        name, offset, full, data.Length);
                    for (int i = 0; i < data.Length; ++i)
                    {
                        if (data[i] < 0x20 || data[i] > 0x7E ||
                            (i > 0 && data[i - 1] != 0)) continue;
                        string value = ReadAscii(data, i);
                        if (value.Length >= 3)
                        {
                            Console.WriteLine("0x{0:X6} {1}", i, value);
                            i += value.Length;
                        }
                    }
                    uint[] anchors = {
                        0x403063CAu, 0x322B18F9u, 0x1930B057u
                    };
                    foreach (uint anchor in anchors)
                    {
                        for (int i = 0; i + 4 <= data.Length; i += 4)
                        {
                            if (BitConverter.ToUInt32(data, i) != anchor)
                                continue;
                            Console.WriteLine(
                                "anchor 0x{0:X8} at 0x{1:X6}", anchor, i);
                            int first = Math.Max(0, i - 0x40);
                            int last = Math.Min(data.Length - 4, i + 0x40);
                            for (int p = first; p <= last; p += 4)
                            {
                                Console.WriteLine(
                                    "  0x{0:X6}: 0x{1:X8}",
                                    p, BitConverter.ToUInt32(data, p));
                            }
                        }
                    }
                    if (args.Length == 3)
                        File.WriteAllBytes(args[2], data);
                    return 0;
                }
            }
            offset += full;
        }
        return 4;
    }
}
