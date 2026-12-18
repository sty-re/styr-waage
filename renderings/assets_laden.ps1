# Laedt die benoetigten CC0-HDRIs und PBR-Texturen von Poly Haven nach renderings\assets\.
$ErrorActionPreference = "Stop"

$Ziel = Join-Path $PSScriptRoot "assets"
New-Item -ItemType Directory -Force -Path $Ziel | Out-Null

$Dateien = @(
    @{ Name = "studio_small_09_2k.hdr"; Url = "https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/2k/studio_small_09_2k.hdr" },
    @{ Name = "lebombo_2k.hdr"; Url = "https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/2k/lebombo_2k.hdr" },
    @{ Name = "oak_veneer_01_diff_2k.jpg"; Url = "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/oak_veneer_01/oak_veneer_01_diff_2k.jpg" },
    @{ Name = "oak_veneer_01_rough_2k.jpg"; Url = "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/oak_veneer_01/oak_veneer_01_rough_2k.jpg" },
    @{ Name = "oak_veneer_01_nor_gl_2k.jpg"; Url = "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/oak_veneer_01/oak_veneer_01_nor_gl_2k.jpg" },
    @{ Name = "kitchen_wood_diff_2k.jpg"; Url = "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/kitchen_wood/kitchen_wood_diff_2k.jpg" },
    @{ Name = "kitchen_wood_rough_2k.jpg"; Url = "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/kitchen_wood/kitchen_wood_rough_2k.jpg" },
    @{ Name = "kitchen_wood_nor_gl_2k.jpg"; Url = "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/kitchen_wood/kitchen_wood_nor_gl_2k.jpg" },
    @{ Name = "beige_wall_001_diff_2k.jpg"; Url = "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/beige_wall_001/beige_wall_001_diff_2k.jpg" },
    @{ Name = "beige_wall_001_rough_2k.jpg"; Url = "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/beige_wall_001/beige_wall_001_rough_2k.jpg" },
    @{ Name = "beige_wall_001_nor_gl_2k.jpg"; Url = "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/beige_wall_001/beige_wall_001_nor_gl_2k.jpg" }
)

foreach ($d in $Dateien) {
    $pfad = Join-Path $Ziel $d.Name
    if (-not (Test-Path $pfad)) {
        Write-Host "Lade $($d.Name) ..."
        Invoke-WebRequest -Uri $d.Url -OutFile $pfad -UseBasicParsing
    }
}
Write-Host "Alle Assets bereit in $Ziel"
