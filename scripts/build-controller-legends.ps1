# Rasterize the host overlay's controller labels. SPDX-License-Identifier: GPL-2.0-only
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string]$AssetsDir
)

$ErrorActionPreference = 'Stop'

$pvz2NotifyBuild = -not (Get-Variable -Name pvz2BuildInProgress -ValueOnly -ErrorAction Ignore)
$pvz2BuildInProgress = $true
$pvz2BuildStatus = 'completed'
try {
    Add-Type -AssemblyName System.Drawing

    $legends = [ordered]@{
        AnnouncementsSelect = 'Select'
        AnnouncementsBack = 'Back'
        AnnouncementsNews = 'News'
        MapEvents = 'Events'
        RailcartMove = 'Move cart'
    }
    $joinPrompt = [ordered]@{
        ChooserJoinPlayer = 'Player 2'
        ChooserJoinPress = 'Press'
        ChooserJoinToJoin = 'to join'
    }
    $mouseLegend = [ordered]@{
        MouseClick = 'Click'
        MouseSensitivity = 'Change sensitivity'
        MouseExit = 'Exit mouse mode'
        MouseChordPlus = '+'
    }
    $reconnectPrompt = [ordered]@{
        ReconnectPlayer1 = 'Player 1, reconnect and press'
        ReconnectPlayer2 = 'Player 2, reconnect and press'
    }
    $fontPath = Join-Path (Split-Path -Parent $PSScriptRoot) 'assets\fonts\FNT_MonsterFonts-HouseofTerror.ttf'
    $fonts = [System.Drawing.Text.PrivateFontCollection]::new()
    $format = [System.Drawing.StringFormat]::GenericTypographic
    $outline = [System.Drawing.Pen]::new([System.Drawing.Color]::Black, 14)
    $reference = [System.Drawing.Drawing2D.GraphicsPath]::new()
    $joinReference = [System.Drawing.Drawing2D.GraphicsPath]::new()
    try {
        $fonts.AddFontFile($fontPath)
        $family = $fonts.Families[0]
        $emSize = 96
        $origin = [System.Drawing.PointF]::Empty
        $regular = [int][System.Drawing.FontStyle]::Regular
        $outline.LineJoin = [System.Drawing.Drawing2D.LineJoin]::Round
        $padding = $outline.Width / 2 + 2

        # Give every label the same baseline and vertical scale, with room for the outline.
        $reference.AddString('Select Back News Events', $family, $regular, $emSize, $origin, $format)
        $footerLine = $reference.GetBounds()
        foreach ($wording in $joinPrompt.Values) {
            $joinReference.AddString($wording, $family, $regular, $emSize, $origin, $format)
        }
        $joinLine = $joinReference.GetBounds()
        foreach ($item in ($legends + $joinPrompt + $mouseLegend + $reconnectPrompt).GetEnumerator()) {
            $path = [System.Drawing.Drawing2D.GraphicsPath]::new()
            try {
                $path.AddString($item.Value, $family, $regular, $emSize, $origin, $format)
                $bounds = $path.GetBounds()
                $line = if ($joinPrompt.Contains($item.Key)) { $joinLine }
                    elseif ($reconnectPrompt.Contains($item.Key) -or $mouseLegend.Contains($item.Key)) { $bounds }
                    else { $footerLine }
                $height = [int][Math]::Ceiling($line.Height + 2 * $padding)
                $width = [int][Math]::Ceiling($bounds.Width + 2 * $padding)
                $tile = [System.Drawing.Bitmap]::new($width, $height)
                try {
                    $graphics = [System.Drawing.Graphics]::FromImage($tile)
                    try {
                        $graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
                        $graphics.TranslateTransform($padding - $bounds.Left, $padding - $line.Top)
                        $graphics.DrawPath($outline, $path)
                        $graphics.FillPath([System.Drawing.Brushes]::White, $path)
                    } finally { $graphics.Dispose() }
                    $tile.Save((Join-Path $AssetsDir ($item.Key + '.png')), [System.Drawing.Imaging.ImageFormat]::Png)
                } finally { $tile.Dispose() }
            } finally { $path.Dispose() }
        }
    } finally {
        $joinReference.Dispose()
        $reference.Dispose()
        $outline.Dispose()
        $format.Dispose()
        $fonts.Dispose()
    }
} catch {
    $pvz2BuildStatus = 'failed'
    throw
} finally {
    if ($pvz2NotifyBuild) {
        & (Join-Path $PSScriptRoot 'send-ntfy.ps1') -Title "Controller legends build $pvz2BuildStatus" `
            -Message "PvZ2 Reflourished controller legends build $pvz2BuildStatus."
    }
}
