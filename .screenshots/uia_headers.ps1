Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes

$mainHwnd = 0
# 找 craftFtp 主窗口
Get-Process craftFtp -ErrorAction SilentlyContinue | ForEach-Object {
    if ($_.MainWindowHandle -ne 0) { $mainHwnd = $_.MainWindowHandle }
}
Write-Output "main hwnd: $mainHwnd"
if ($mainHwnd -eq 0) { Write-Output "NO MAIN WINDOW"; exit }

$root = [System.Windows.Automation.AutomationElement]::FromHandle($mainHwnd)
$all = $root.FindAll([System.Windows.Automation.TreeScope]::Descendants,
      [System.Windows.Automation.Condition]::TrueCondition)

# 找所有 HeaderItem（列头）
$headers = $root.FindAll([System.Windows.Automation.TreeScope]::Descendants,
    (New-Object System.Windows.Automation.PropertyCondition(
        [System.Windows.Automation.AutomationElement]::ControlTypeProperty,
        [System.Windows.Automation.ControlType]::HeaderItem)))
Write-Output "HeaderItem count: $($headers.Count)"
foreach($h in $headers){
    $r = $h.Current.BoundingRectangle
    Write-Output ("  HDR rect=({0},{1},{2},{3}) name=[{4}]" -f $r.X,$r.Y,$r.Width,$r.Height,$h.Current.Name)
}

# 找所有 Header 容器，输出其子项
$hdrs = $root.FindAll([System.Windows.Automation.TreeScope]::Descendants,
    (New-Object System.Windows.Automation.PropertyCondition(
        [System.Windows.Automation.AutomationElement]::ControlTypeProperty,
        [System.Windows.Automation.ControlType]::Header)))
Write-Output "Header containers: $($hdrs.Count)"
foreach($hc in $hdrs){
    $r = $hc.Current.BoundingRectangle
    Write-Output ("HEADER rect=({0},{1},{2},{3})" -f $r.X,$r.Y,$r.Width,$r.Height)
}
