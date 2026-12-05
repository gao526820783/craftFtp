$src = @"
using System;
using System.Text;
using System.Runtime.InteropServices;
public class H3 {
  public delegate bool CB(IntPtr h, IntPtr l);
  [StructLayout(LayoutKind.Sequential)] public struct PT { public int x; public int y; }
  [StructLayout(LayoutKind.Sequential)] public struct RC { public int l; public int t; public int r; public int b; }
  [DllImport("user32.dll")] public static extern bool EnumWindows(CB c, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr p, CB c, IntPtr l);
  [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern int GetDlgCtrlID(IntPtr h);
  [DllImport("user32.dll")] [DllImport("user32.dll",EntryPoint="SendMessage")] public static extern IntPtr SendMsgI(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] [DllImport("user32.dll",EntryPoint="SendMessage")] public static extern IntPtr SendMsgR(IntPtr h, uint m, IntPtr w, ref RC r);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref PT p);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, uint dx, uint dy, uint d, UIntPtr e);
  public static IntPtr main=IntPtr.Zero, rem=IntPtr.Zero;
}
"@
Add-Type -TypeDefinition $src
$target = [uint32]$args[0]

$cb = [H3+CB]{ param($h,$l)
  $sb = New-Object System.Text.StringBuilder 128
  [void][H3]::GetClassName($h,$sb,128)
  if ($sb.ToString() -like "*CraftFtpMain*" -and [H3]::IsWindowVisible($h)) {
    $p=[uint32]0; [void][H3]::GetWindowThreadProcessId($h,[ref]$p)
    if ($p -eq $target) { [H3]::main=$h; return $false }
  }
  return $true }
[void][H3]::EnumWindows($cb,[IntPtr]::Zero)
Write-Output ("main=0x{0:X}" -f [H3]::main.ToInt64())
if ([H3]::main -eq [IntPtr]::Zero) { Write-Output "NO_MAIN"; exit 1 }

$cb2 = [H3+CB]{ param($h,$l)
  $sb = New-Object System.Text.StringBuilder 64
  [void][H3]::GetClassName($h,$sb,64)
  if ($sb.ToString() -eq "SysListView32" -and [H3]::GetDlgCtrlID($h) -eq 2003) { [H3]::rem=$h }
  return $true }
[void][H3]::EnumChildWindows([H3]::main,$cb2,[IntPtr]::Zero)
Write-Output ("rem=0x{0:X}" -f [H3]::rem.ToInt64())
if ([H3]::rem -eq [IntPtr]::Zero) { Write-Output "NO_REM"; exit 1 }

$hdr = [H3]::SendMsgI([H3]::rem, 0x101F, [IntPtr]::Zero, [IntPtr]::Zero)
Write-Output ("hdr=0x{0:X}" -f $hdr.ToInt64())
if ($hdr -eq [IntPtr]::Zero) { Write-Output "NO_HDR"; exit 1 }
$rc = New-Object H3+RC
[void][H3]::SendMsgR($hdr, 0x1207, [IntPtr]4, [ref]$rc)
$pt = New-Object H3+PT
$pt.x = [int](($rc.l+$rc.r)/2); $pt.y = [int](($rc.t+$rc.b)/2)
[void][H3]::ClientToScreen($hdr, [ref]$pt)
Write-Output ("ATTR_RECT l={0} t={1} r={2} b={3}" -f $rc.l,$rc.t,$rc.r,$rc.b)
Write-Output ("CENTER_SCREEN={0},{1}" -f $pt.x,$pt.y)
[H3]::SetCursorPos($pt.x,$pt.y) | Out-Null; Start-Sleep -Milliseconds 250
[H3]::mouse_event([uint32]2,[uint32]0,[uint32]0,[uint32]0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 60
[H3]::mouse_event([uint32]4,[uint32]0,[uint32]0,[uint32]0,[UIntPtr]::Zero)
Write-Output "CLICKED"
