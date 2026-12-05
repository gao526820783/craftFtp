
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes
$el = [System.Windows.Automation.AutomationElement]::FromHandle(5637652)
# 找所有 HeaderItem（列头）
$cond = New-Object System.Windows.Automation.PropertyCondition(
    [System.Windows.Automation.AutomationElement]::ControlTypeProperty,
    [System.Windows.Automation.ControlType]::HeaderItem)
$headers = $el.FindAll([System.Windows.Automation.TreeScope]::Descendants, $cond)
Write-Output "HeaderItem count: $($headers.Count)"
foreach($h in $headers){ Write-Output "  [$($h.Current.Name)]" }
# 也输出远程列表里的行文本（前几行的各列）
Write-Output "=== DataItems (rows) ==="
$dcond = New-Object System.Windows.Automation.PropertyCondition(
    [System.Windows.Automation.AutomationElement]::ControlTypeProperty,
    [System.Windows.Automation.ControlType]::DataItem)
$rows = $el.FindAll([System.Windows.Automation.TreeScope]::Descendants, $dcond)
$i=0
foreach($r in $rows){
  if($i -ge 6){break}
  $t=$r.Current.Name
  Write-Output "ROW: $t"
  $i++
}
