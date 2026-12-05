
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes
$el = [System.Windows.Automation.AutomationElement]::FromHandle(7996930)
$all = $el.FindAll([System.Windows.Automation.TreeScope]::Descendants,
      [System.Windows.Automation.Condition]::TrueCondition)
$i=0
foreach($e in $all){
  if($i -ge 25){break}
  $n = $e.Current.Name
  $t = $e.Current.ControlType.ProgrammaticName
  if($n -and $t -notin @("ControlType.Custom")){ Write-Output "[$t] $n"; $i++ }
}
