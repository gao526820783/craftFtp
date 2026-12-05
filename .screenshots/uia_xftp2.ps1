
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes
$proc = Get-Process -Id 14988
$hwnd = $proc.MainWindowHandle
Write-Output "MainWindowHandle: $hwnd"
$el = [System.Windows.Automation.AutomationElement]::FromHandle($hwnd)
$all = $el.FindAll([System.Windows.Automation.TreeScope]::Descendants,
      [System.Windows.Automation.Condition]::TrueCondition)
$i=0
foreach($e in $all){
  if($i -ge 40){break}
  $n = $e.Current.Name
  $t = $e.Current.ControlType.ProgrammaticName
  if($n){ Write-Output "[$t] $n"; $i++ }
}
