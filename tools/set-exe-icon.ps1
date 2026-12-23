# Gives a Windows executable the game's icon (game/assets/branding/icon.ico) in Explorer, on the
# desktop and in the taskbar. Uses Windows' own resource calls, so nothing has to be installed.
# The signature of a signed executable would no longer match its contents, so it is left out of
# the copy: run this only on copies made for a package.
#   tools/set-exe-icon.ps1 -Exe build\playtest\Societas.exe
param([Parameter(Mandatory)][string]$Exe, [string]$Icon = "")
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\common.ps1"
if (-not $Icon) { $Icon = Join-Path (Get-RepoRoot) "game\assets\branding\icon.ico" }
$Exe = (Resolve-Path $Exe).Path
$ico = [IO.File]::ReadAllBytes((Resolve-Path $Icon).Path)

if (-not ("Societas.ExeIcon" -as [type])) {
Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.IO;
using System.Runtime.InteropServices;
namespace Societas {
public static class ExeIcon {
    const int RT_ICON = 3, RT_GROUP_ICON = 14;
    delegate bool NameProc(IntPtr module, IntPtr type, IntPtr name, IntPtr param);
    delegate bool LangProc(IntPtr module, IntPtr type, IntPtr name, ushort lang, IntPtr param);
    [DllImport("kernel32", SetLastError = true, CharSet = CharSet.Unicode)] static extern IntPtr LoadLibraryExW(string file, IntPtr zero, uint flags);
    [DllImport("kernel32", SetLastError = true)] static extern bool FreeLibrary(IntPtr module);
    [DllImport("kernel32", SetLastError = true)] static extern bool EnumResourceNamesW(IntPtr module, IntPtr type, NameProc proc, IntPtr param);
    [DllImport("kernel32", SetLastError = true)] static extern bool EnumResourceLanguagesW(IntPtr module, IntPtr type, IntPtr name, LangProc proc, IntPtr param);
    [DllImport("kernel32", SetLastError = true, CharSet = CharSet.Unicode)] static extern IntPtr BeginUpdateResourceW(string file, bool deleteAll);
    [DllImport("kernel32", SetLastError = true, CharSet = CharSet.Unicode)] static extern bool UpdateResourceW(IntPtr update, IntPtr type, IntPtr name, ushort lang, byte[] data, uint size);
    [DllImport("kernel32", SetLastError = true)] static extern bool EndUpdateResourceW(IntPtr update, bool discard);
    [DllImport("imagehlp", SetLastError = true)] static extern bool ImageRemoveCertificate(IntPtr file, uint index);
    [DllImport("imagehlp", SetLastError = true)] static extern bool ImageEnumerateCertificates(IntPtr file, ushort type, out uint count, IntPtr indices, uint indexCount);

    struct Entry { public int Type; public string Text; public IntPtr Id; public ushort Lang; }

    static List<Entry> Existing(string exe) {
        var found = new List<Entry>();
        IntPtr module = LoadLibraryExW(exe, IntPtr.Zero, 0x22); // as a data file
        if (module == IntPtr.Zero) throw new Win32Exception();
        try {
            foreach (int type in new[] { RT_ICON, RT_GROUP_ICON }) {
                int kind = type;
                EnumResourceNamesW(module, (IntPtr)type, (m, t, name, p) => {
                    bool number = ((ulong)name.ToInt64() >> 16) == 0;
                    string text = number ? null : Marshal.PtrToStringUni(name);
                    EnumResourceLanguagesW(m, t, name, (m2, t2, n2, lang, p2) => {
                        found.Add(new Entry { Type = kind, Text = text, Id = number ? name : IntPtr.Zero, Lang = lang });
                        return true;
                    }, IntPtr.Zero);
                    return true;
                }, IntPtr.Zero);
            }
        } finally { FreeLibrary(module); }
        return found;
    }

    public static int Certificates(string exe, bool remove) {
        using (var f = new FileStream(exe, FileMode.Open, FileAccess.ReadWrite)) {
            IntPtr handle = f.SafeFileHandle.DangerousGetHandle();
            uint count;
            if (!ImageEnumerateCertificates(handle, 0xffff, out count, IntPtr.Zero, 0)) return 0;
            for (uint i = count; remove && i > 0; i--)
                if (!ImageRemoveCertificate(handle, i - 1)) throw new Win32Exception();
            return (int)count;
        }
    }

    public static int Set(string exe, byte[] ico) {
        var old = Existing(exe);
        int count = BitConverter.ToUInt16(ico, 4);
        IntPtr update = BeginUpdateResourceW(exe, false);
        if (update == IntPtr.Zero) throw new Win32Exception();
        bool done = false;
        try {
            foreach (var e in old) {
                IntPtr text = e.Text == null ? IntPtr.Zero : Marshal.StringToHGlobalUni(e.Text);
                bool ok = UpdateResourceW(update, (IntPtr)e.Type, e.Text == null ? e.Id : text, e.Lang, null, 0);
                int error = Marshal.GetLastWin32Error();
                if (text != IntPtr.Zero) Marshal.FreeHGlobal(text);
                if (!ok) throw new Win32Exception(error);
            }
            // An .ico file's directory, with each picture's file offset replaced by its resource number.
            var group = new MemoryStream();
            group.Write(ico, 0, 6);
            for (int i = 0; i < count; i++) {
                int entry = 6 + 16 * i;
                int size = BitConverter.ToInt32(ico, entry + 8), at = BitConverter.ToInt32(ico, entry + 12);
                var picture = new byte[size];
                Buffer.BlockCopy(ico, at, picture, 0, size);
                if (!UpdateResourceW(update, (IntPtr)RT_ICON, (IntPtr)(i + 1), 1033, picture, (uint)size)) throw new Win32Exception();
                group.Write(ico, entry, 12);
                group.Write(BitConverter.GetBytes((ushort)(i + 1)), 0, 2);
            }
            var directory = group.ToArray();
            if (!UpdateResourceW(update, (IntPtr)RT_GROUP_ICON, (IntPtr)1, 1033, directory, (uint)directory.Length)) throw new Win32Exception();
            done = true;
        } finally {
            if (!EndUpdateResourceW(update, !done) && done) throw new Win32Exception();
        }
        return count;
    }
}
}
'@
}
$signatures = [Societas.ExeIcon]::Certificates($Exe, $true)
$sizes = [Societas.ExeIcon]::Set($Exe, $ico)
$note = if ($signatures) { " (its old signature removed)" } else { "" }
Write-Host "Icon set on $Exe, $sizes sizes$note"
