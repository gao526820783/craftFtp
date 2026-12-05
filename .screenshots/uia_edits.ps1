
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes

$root = [System.Windows.Automation.AutomationElement]::FromHandle(4392206)
$cond = [System.Windows.Automation.Condition]::TrueCondition
$all = $root.FindAll([System.Windows.Automation.TreeScope]::Descendants, $cond)

function SetText($el, $val){
  $p = $null
  if($el.TryGetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern, [ref]$p)){
    $p.SetValue($val); return $true
  }
  return $false
}

foreach($e in $all){
  $n = $e.Current.Name
  $t = $e.Current.ControlType.ProgrammaticName
  # 主机框
  if($t -eq "ControlType.Edit"){
    $aid = $e.Current.AutomationId
    Write-Output "EDIT aid=$aid name=$n"
  }
}
