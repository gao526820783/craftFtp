
Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes
# 找到安全警告窗口
$root = [System.Windows.Automation.AutomationElement]::RootElement
$cond = New-Object System.Windows.Automation.PropertyCondition(
    [System.Windows.Automation.AutomationElement]::NameProperty, "SSH安全警告")
$dlg = $root.FindFirst([System.Windows.Automation.TreeScope]::Children, $cond)
if($dlg){
    Write-Output "找到对话框: $($dlg.Current.Name)"
    $btnCond = New-Object System.Windows.Automation.PropertyCondition(
        [System.Windows.Automation.AutomationElement]::NameProperty, "接受并保存(S)")
    $btn = $dlg.FindFirst([System.Windows.Automation.TreeScope]::Descendants, $btnCond)
    if($btn){
        Write-Output "点击 接受并保存"
        $inv = $btn.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern)
        $inv.Invoke()
    } else {
        Write-Output "未找到按钮"
    }
} else {
    Write-Output "未找到对话框"
}
Start-Sleep -Seconds 3
