param(
    [ValidateSet("studio", "train-policy", "stream-bridge", "rebuild-city", "render-presets")]
    [string]$Mode = "studio",
    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$ExtraArgs
)

$WorkspaceWsl = "/mnt/d/1-Projects/0-Indus-Valley-Civilization"
$ExtraJoined = ($ExtraArgs -join " ")
wsl.exe bash -lc "cd '$WorkspaceWsl' && ./scripts/run_ivc.sh $Mode $ExtraJoined"
