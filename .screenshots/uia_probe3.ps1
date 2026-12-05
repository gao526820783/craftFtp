
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes
$el = [System.Windows.Automation.AutomationElement]::FromHandle(15073876)
$all = $el.FindAll([System.Windows.Automation.TreeScope]::Descendants,
      [System.Windows.Automation.Condition]::TrueCondition)
$i=0
foreach($e in $all){
  if($i -ge 45){break}
  $n = $e.Current.Name
  if($n){ Write-Output ("[$($e.Current.ControlType.ProgrammaticName)] $n"); $i++ }
}
