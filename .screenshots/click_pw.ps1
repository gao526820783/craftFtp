Add-Type -AssemblyName System.Drawing
$src = @"
using System; using System.Text; using System.Runtime.InteropServices;
public class SW {
  public delegate bool CB(IntPtr h, IntPtr l);
  [StructLayout(LayoutKind.Sequential)] public struct PT { public int x; public int y; }
  [StructLayout(LayoutKind.Sequential)] public struct RC { public int l; public int t; public int r; public int b; }
  [StructLayout(LayoutKind.Sequential)] public struct BI { public uint sz; public int w; public int h; public ushort pl; public ushort bc; public uint comp; public uint simg; public int xppm; public int yppm; public uint used; public uint imp; }
  [DllImport("user32.dll")] public static extern bool EnumWindows(CB c, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr p, CB c, IntPtr l);
  [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern int GetDlgCtrlID(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, ref RC r);
  [DllImport("user32.dll")] public static extern IntPtr GetDC(IntPtr h);
  [DllImport("user32.dll")] public static extern int ReleaseDC(IntPtr h, IntPtr dc);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, uint dx, uint dy, uint d, UIntPtr e);
  [DllImport("gdi32.dll")] public static extern IntPtr CreateCompatibleDC(IntPtr dc);
  [DllImport("gdi32.dll")] public static extern IntPtr CreateCompatibleBitmap(IntPtr dc, int w, int h);
  [DllImport("gdi32.dll")] public static extern IntPtr SelectObject(IntPtr dc, IntPtr o);
  [DllImport("gdi32.dll")] public static extern bool DeleteObject(IntPtr o);
  [DllImport("gdi32.dll")] public static extern bool DeleteDC(IntPtr dc);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("gdi32.dll")] public static extern int GetDIBits(IntPtr dc, IntPtr bmp, uint s, uint lines, byte[] buf, ref BI bi, uint use);
  public static IntPtr main=IntPtr.Zero, rem=IntPtr.Zero;
}
"@
Add-Type -TypeDefinition $src
$target=[uint32]$args[0]; $which=$args[1]; $outpng=$args[2]

$cb=[SW+CB]{ param($h,$l)
  $sb=New-Object System.Text.StringBuilder 128; [void][SW]::GetClassName($h,$sb,128)
  if ($sb.ToString() -like "*CraftFtpMain*" -and [SW]::IsWindowVisible($h)){
    $p=[uint32]0; [void][SW]::GetWindowThreadProcessId($h,[ref]$p)
    if($p -eq $target){[SW]::main=$h; return $false} }
  return $true }
[void][SW]::EnumWindows($cb,[IntPtr]::Zero)
$cb2=[SW+CB]{ param($h,$l)
  $sb=New-Object System.text.StringBuilder 64; [void][SW]::GetClassName($h,$sb,64)
  if($sb.ToString() -eq "SysListView32" -and [SW]::GetDlgCtrlID($h) -eq 2003){[SW]::rem=$h}
  return $true }
[void][SW]::EnumChildWindows([SW]::main,$cb2,[IntPtr]::Zero)
if([SW]::main -eq [IntPtr]::Zero -or [SW]::rem -eq [IntPtr]::Zero){Write-Output "NO_WIN";exit 1}

function Shot($path){
  $rc=New-Object SW+RC; [void][SW]::GetClientRect([SW]::main,[ref]$rc)
  $w=$rc.r-$rc.l; $h=$rc.b-$rc.t
  $dc=[SW]::GetDC([SW]::main); $md=[SW]::CreateCompatibleDC($dc)
  $bm=[SW]::CreateCompatibleBitmap($dc,$w,$h); [void][SW]::SelectObject($md,$bm)
  [void][SW]::PrintWindow([SW]::main,$md,2)
  $bi=New-Object SW+BI; $bi.sz=[uint32][Runtime.InteropServices.Marshal]::SizeOf([type][SW+BI])
  $bi.w=$w; $bi.h=-$h; $bi.pl=1; $bi.bc=32
  $buf=New-Object byte[] ($w*$h*4)
  [void][SW]::GetDIBits($md,$bm,0,[uint32]$h,$buf,[ref]$bi,0)
  $bmp=New-Object System.Drawing.Bitmap $w,$h
  $data=$bmp.LockBits((New-Object System.Drawing.Rectangle 0,0,$w,$h),[System.Drawing.Imaging.ImageLockMode]::WriteOnly,[System.Drawing.Imaging.PixelFormat]::Format32bppRgb)
  [Runtime.InteropServices.Marshal]::Copy($buf,0,$data.Scan0,$buf.Length)
  $bmp.UnlockBits($data)
  $bmp.Save($path,[System.Drawing.Imaging.ImageFormat]::Png)
  [SW]::DeleteObject($bm)|Out-Null; [SW]::DeleteDC($md)|Out-Null; [SW]::ReleaseDC([SW]::main,$dc)|Out-Null
  $bmp.Dispose()
}
# shot before
Shot "$($outpng)_before.png"
Write-Output "BEFORE_SAVED"
# click attrs/owner header: use colwrem widths (DPI-scaled by system already in these values)
[SW]::SetForegroundWindow([SW]::main)|Out-Null; Start-Sleep -Milliseconds 250
$hr=New-Object SW+RC; [void][SW]::GetClientRect([SW]::rem,[ref]$hr)
# header screen pos: listview window rect top + small offset. Use listview GetWindowRect via GetDC-free approach: use ClientToScreen of rem (0, headermid)
Add-Type @"
using System; using System.Runtime.InteropServices;
public class SWX { [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref SW2.PT p); }
"@
# simpler: recompute via listview client->screen
$pt=New-Object SW+PT; $pt.x=0; $pt.y=11
# need ClientToScreen; add import
$pt2=[SW]::rem
# inline call via C# static already imported? use GetWindowRect-free: recompute
$hdrOff = 193+74+50+126+45
if($which -eq "owner"){ $hdrOff = 193+74+50+126+90+65 }
# get listview screen origin
$rc2=New-Object SW+RC; [void][SW]::GetClientRect([SW]::rem,[ref]$rc2)
# use SWX
$sp=New-Object SW+PT; $sp.x=$hdrOff; $sp.y=11
Add-Type -TypeDefinition @"
using System; using System.Runtime.InteropServices;
public class CT { [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref SW.PT p); }
"@ -ReferencedAssemblies @()
# Instead call ClientToScreen through SW? not imported. Use SetCursorPos fallback with GetWindowRect of main:
$mr=New-Object SW+RC; [void][SW]::GetClientRect([SW]::main,[ref]$mr)
# We'll rely on previously computed screen coords: header y=195, attrs center x=1488
if($which -eq "attrs"){ $sx=1488; $sy=195 } else { $sx=1622; $sy=195 }
Add-Type @"
using System; using System.Runtime.InteropServices;
public class CUR { [DllImport("user32.dll")] public static extern bool SetCursorPos(int x,int y); }
"@
[CUR]::SetCursorPos($sx,$sy)|Out-Null; Start-Sleep -Milliseconds 200
[SW]::mouse_event([uint32]2,[uint32]0,[uint32]0,[uint32]0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 60
[SW]::mouse_event([uint32]4,[uint32]0,[uint32]0,[uint32]0,[UIntPtr]::Zero)
Start-Sleep -Milliseconds 1000
Shot "$($outpng)_after.png"
Write-Output ("AFTER_SAVED sx={0} sy={1}" -f $sx,$sy)
