Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
$src = @"
using System; using System.Text; using System.Runtime.InteropServices;
public class SH {
  public delegate bool CB(IntPtr h, IntPtr l);
  [StructLayout(LayoutKind.Sequential)] public struct PT { public int x; public int y; }
  [StructLayout(LayoutKind.Sequential)] public struct RC { public int l; public int t; public int r; public int b; }
  [DllImport("user32.dll")] public static extern bool EnumWindows(CB c, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr p, CB c, IntPtr l);
  [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern int GetDlgCtrlID(IntPtr h);
  [DllImport("user32.dll",EntryPoint="SendMessage")] public static extern IntPtr MsgI(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, ref RC r);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref PT p);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, uint dx, uint dy, uint d, UIntPtr e);
  public static IntPtr main=IntPtr.Zero, rem=IntPtr.Zero;
}
"@
Add-Type -TypeDefinition $src
$target = [uint32]$args[0]
$which  = $args[1]   # "attrs" or "owner"
$outpng = $args[2]

$cb = [SH+CB]{ param($h,$l)
  $sb=New-Object System.Text.StringBuilder 128; [void][SH]::GetClassName($h,$sb,128)
  if ($sb.ToString() -like "*CraftFtpMain*" -and [SH]::IsWindowVisible($h)) {
    $p=[uint32]0; [void][SH]::GetWindowThreadProcessId($h,[ref]$p)
    if ($p -eq $target){[SH]::main=$h; return $false} }
  return $true }
[void][SH]::EnumWindows($cb,[IntPtr]::Zero)
if ([SH]::main -eq [IntPtr]::Zero){Write-Output "NO_MAIN";exit 1}
$cb2 = [SH+CB]{ param($h,$l)
  $sb=New-Object System.text.StringBuilder 64; [void][SH]::GetClassName($h,$sb,64)
  if ($sb.ToString() -eq "SysListView32" -and [SH]::GetDlgCtrlID($h) -eq 2003){[SH]::rem=$h}
  return $true }
[void][SH]::EnumChildWindows([SH]::main,$cb2,[IntPtr]::Zero)
if ([SH]::rem -eq [IntPtr]::Zero){Write-Output "NO_REM";exit 1}
Write-Output ("main=0x{0:X} rem=0x{1:X}" -f [SH]::main.ToInt64(),[SH]::rem.ToInt64())

# remote listview client rect -> screen, and header rows inside it
[SH]::SetForegroundWindow([SH]::main) | Out-Null; Start-Sleep -Milliseconds 200
$lvr = New-Object SH+RC; [void][SH]::GetWindowRect([SH]::rem,[ref]$lvr)
# header is at top of listview client; row height ~ per DPI. use LVM via col widths:
# accumulate column widths from known colwrem (name,size,type,time,attrs,owner)
$widths = @(193,74,50,126,90,130)
$hdrY = 11   # half of header height (~22px) inside listview top
if ($which -eq "attrs"){ $xcol = 193+74+50+126+45 } else { $xcol = 193+74+50+126+90+65 }
$pt = New-Object SH+PT; $pt.x = $lvr.l + $xcol; $pt.y = $lvr.t + $hdrY
Write-Output ("CLICK_SCREEN={0},{1}" -f $pt.x,$pt.y)
[SH]::mouse_event([uint32]2,[uint32]0,[uint32]0,[uint32]0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 60
[SH]::mouse_event([uint32]4,[uint32]0,[uint32]0,[uint32]0,[UIntPtr]::Zero)
Start-Sleep -Milliseconds 900
Write-Output "CLICKED"
# capture whole main window region
$mr = New-Object SH+RC; [void][SH]::GetWindowRect([SH]::main,[ref]$mr)
$w = $mr.r-$mr.l; $h = $mr.b-$mr.t
$bmp = New-Object System.Drawing.Bitmap $w,$h
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.CopyFromScreen($mr.l,$mr.t,0,0,(New-Object System.Drawing.Size $w,$h))
$bmp.Save($outpng,[System.Drawing.Imaging.ImageFormat]::Png)
$g.Dispose(); $bmp.Dispose()
Write-Output ("SAVED {0} ({1}x{2})" -f $outpng,$w,$h)
