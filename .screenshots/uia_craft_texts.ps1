
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes
# craftFtp 远程面板文本
$el = [System.Windows.Automation.AutomationElement]::FromHandle(15073876)
$all = $el.FindAll([System.Windows.Automation.TreeScope]::Descendants,
      [System.Windows.Automation.Condition]::TrueCondition)
Write-Output "===== craftFtp texts ====="
$i=0
foreach($e in $all){
  $n=$e.Current.Name; $t=$e.Current.ControlType.ProgrammaticName
  if($n -and $n.Length -gt 1){ Write-Output "$n"; $i++ }
}
