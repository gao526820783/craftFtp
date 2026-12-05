Add-Type -AssemblyName UIAutomationClient
Add-Type -AssemblyName UIAutomationTypes

$mainHwnd = 0
Get-Process craftFtp -ErrorAction SilentlyContinue | ForEach-Object {
    if ($_.MainWindowHandle -ne 0) { $mainHwnd = $_.MainWindowHandle }
}
Write-Output "main hwnd: $mainHwnd"
if ($mainHwnd -eq 0) { Write-Output "NO MAIN WINDOW"; exit }

$root = [System.Windows.Automation.AutomationElement]::FromHandle($mainHwnd)
$headers = $root.FindAll([System.Windows.Automation.TreeScope]::Descendants,
    (New-Object System.Windows.Automation.PropertyCondition(
        [System.Windows.Automation.AutomationElement]::ControlTypeProperty,
        [System.Windows.Automation.ControlType]::HeaderItem)))
Write-Output "HeaderItem count: $($headers.Count)"
foreach($h in $headers){
    $r = $h.Current.BoundingRectangle
    Write-Output ("  HDR y={0} w={1} name=[{2}]" -f $r.Y, $r.Width, $h.Current.Name)
}
