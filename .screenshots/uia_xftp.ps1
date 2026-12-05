
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes
$el = [System.Windows.Automation.AutomationElement]::FromHandle(3017290)
$all = $el.FindAll([System.Windows.Automation.TreeScope]::Descendants,
      [System.Windows.Automation.Condition]::TrueCondition)
foreach($e in $all){
  $t = $e.Current.ControlType.ProgrammaticName
  if($t -in @("ControlType.Edit","ControlType.ComboBox","ControlType.Button")){
    $n=$e.Current.Name; $aid=$e.Current.AutomationId
    Write-Output "$t | aid=$aid | name=$n"
  }
}
