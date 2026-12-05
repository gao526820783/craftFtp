
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes

function Get-TreeText($hwnd, $max=40) {
  $el = [System.Windows.Automation.AutomationElement]::FromHandle($hwnd)
  $all = $el.FindAll([System.Windows.Automation.TreeScope]::Descendants,
        [System.Windows.Automation.Condition]::TrueCondition)
  $i=0
  foreach($e in $all){
    if($i -ge $max){break}
    $n = $e.Current.Name
    if($n){ Write-Output ("[$($e.Current.ControlType.ProgrammaticName)] $n") ; $i++ }
  }
}
Write-Output "===== craftFtp (hwnd 2491202) ====="
Get-TreeText 2491202 35
Write-Output "===== Xftp (hwnd 3017290) ====="
Get-TreeText 3017290 35
