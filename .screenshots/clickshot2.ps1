Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
$src = @"
using System; using System.Text; using System.Runtime.InteropServices;
public class SH2 {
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
  [DllImport("user32.dll",EntryPoint="GetWindowRect")] public static extern bool GetWinRect(IntPtr h, ref RC r);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, uint dx, uint dy, uint d, UIntPtr e);
  public static IntPtr main=IntPtr.Zero, rem=IntPtr.Zero;
}
"@
Add-Type -TypeDefinition $src
$target = [uint32]$args[0]; $which = $args[1]; $outpng = $args[2]

$cb = [SH2+CB]{ param($h,$l)
  $sb=New-Object System.Text.StringBuilder 128; [void][SH2]::GetClassName($h,$sb,128)
  if ($sb.ToString() -like "*CraftFtpMain*" -and [SH2]::IsWindowVisible($h)) {
    $p=[uint32]0; [void][SH2]::GetWindowThreadProcessId($h,[ref]$p)
    if ($p -eq $target){[SH2]::main=$h; return $false} }
  return $true }
[void][SH2]::EnumWindows($cb,[IntPtr]::Zero)
if ([SH2]::main -eq [IntPtr]::Zero){Write-Output "NO_MAIN";exit 1}
$cb2 = [SH2+CB]{ param($h,$l)
  $sb=New-Object System.text.StringBuilder 64; [void][SH2]::GetClassName($h,$sb,64)
  if ($sb.ToString() -eq "SysListView32" -and [SH2]::GetDlgCtrlID($h) -eq 2003){[SH2]::rem=$h}
  return $true }
[void][SH2]::EnumChildWindows([SH2]::main,$cb2,[IntPtr]::Zero)
if ([SH2]::rem -eq [IntPtr]::Zero){Write-Output "NO_REM";exit 1}

[SH2]::SetForegroundWindow([SH2]::main) | Out-Null; Start-Sleep -Milliseconds 300
# header control is child of listview
$hdr = [SH2]::MsgI([SH2]::rem, 0x101F, [IntPtr]::Zero, [IntPtr]::Zero)
$hr = New-Object SH2+RC; [void][SH2]::GetWinRect($hdr,[ref]$hr)
Write-Output ("HEADER screen l={0} t={1} r={2} b={3} h={4}" -f $hr.l,$hr.t,$hr.r,$hr.b,($hr.b-$hr.t))
# column x within header: accumulate widths (header cols in display order)
$widths = @(193,74,50,126,90,130)
if ($which -eq "attrs"){ $off = 193+74+50+126+45 } else { $off = 193+74+50+126+90+65 }
$cx = $hr.l + $off; $cy = $hr.t + [int](($hr.b-$hr.t)/2)
Write-Output ("CLICK_SCREEN={0},{1}" -f $cx,$cy)
[SH2]::mouse_event([uint32]2,[uint32]0,[uint32]0,[uint32]0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 60
[SH2]::mouse_event([uint32]4,[uint32]0,[uint32]0,[uint32]0,[UIntPtr]::Zero)
Start-Sleep -Milliseconds 1000
Write-Output "CLICKED"
$mr = New-Object SH2+RC; [void][SH2]::GetWinRect([SH2]::main,[ref]$mr)
$w=$mr.r-$mr.l; $h=$mr.b-$mr.t
$bmp=New-Object System.Drawing.Bitmap $w,$h
$g=[System.Drawing.Graphics]::FromImage($bmp)
$g.CopyFromScreen($mr.l,$mr.t,0,0,(New-Object System.Drawing.Size $w,$h))
$bmp.Save($outpng,[System.Drawing.Imaging.ImageFormat]::Png)
$g.Dispose(); $bmp.Dispose()
Write-Output ("SAVED {0}" -f $outpng)
