<#
Erzeugt alle fotorealistischen Bilder der Styr-Waage in einem Zug neu:
1. Laedt fehlende CC0-Assets (Poly Haven) nach renderings\assets\.
2. Exportiert die aktuelle Geometrie aus gehaeuse\ nach renderings\build\.
3. Rendert alle 35 Studio-, Nah-, Explosions- und Kuechenbilder nach renderings\bilder\,
   davon 7 mit Alu- oder Steinplatte und 4 mit der Metallhaube (gehaeuse\metallhaube.py).

Aufruf:
    .\renderings\alle.ps1
    .\renderings\alle.ps1 -Variante blende -Samples 192
#>
param(
    [string]$Variante = "blende",
    [int]$Samples = 192,
    [string]$Blender = "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe",
    [switch]$OhneExport
)

$ErrorActionPreference = "Stop"
$Repo = Split-Path -Parent $PSScriptRoot
$Python = Join-Path $Repo "gehaeuse\.venv\Scripts\python.exe"
$ExportSkript = Join-Path $PSScriptRoot "export.py"
$SzeneSkript = Join-Path $PSScriptRoot "szene.py"
$BilderDir = Join-Path $PSScriptRoot "bilder"
$BuildDir = Join-Path $PSScriptRoot "build"

New-Item -ItemType Directory -Force -Path $BilderDir, $BuildDir | Out-Null

# 1. CC0-Assets sicherstellen
& (Join-Path $PSScriptRoot "assets_laden.ps1")

# 2. Geometrie frisch aus gehaeuse/ exportieren
if (-not $OhneExport) {
    Write-Host "Exportiere Geometrie fuer Variante '$Variante' ..."
    foreach ($p in @("petg", "alu", "stein")) {
        & $Python $ExportSkript --variante $Variante --platte $p
        if ($LASTEXITCODE -ne 0) { throw "export.py fehlgeschlagen (Exit $LASTEXITCODE)" }
        & $Python $ExportSkript --variante $Variante --platte $p --haube metall
        if ($LASTEXITCODE -ne 0) { throw "export.py --haube metall fehlgeschlagen (Exit $LASTEXITCODE)" }
    }
}

# 3. Alle Bilder rendern (Platte: petg, wenn nicht angegeben)
$Auftraege = @(
    # Produktbilder auf neutralem Studiohintergrund (Graphit und Weiss, je 2400x1600, durchgehend scharf)
    @{ Szene = "studio-dreiviertel";  Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "studio-dreiviertel-graphit.png" },
    @{ Szene = "studio-dreiviertel";  Schema = "weiss";   Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "studio-dreiviertel-weiss.png" },
    @{ Szene = "studio-vorn";         Schema = "graphit"; Bild = "kochen-ziel.png";           Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "studio-vorn-graphit.png" },
    @{ Szene = "studio-vorn";         Schema = "weiss";   Bild = "kochen-ziel.png";           Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "studio-vorn-weiss.png" },
    @{ Szene = "studio-seite";        Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "studio-seite-graphit.png" },
    @{ Szene = "studio-seite";        Schema = "weiss";   Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "studio-seite-weiss.png" },
    @{ Szene = "studio-oben";         Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "studio-oben-graphit.png" },
    @{ Szene = "studio-oben";         Schema = "weiss";   Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "studio-oben-weiss.png" },
    @{ Szene = "studio-hinten-unten"; Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "studio-hinten-unten-graphit.png" },
    @{ Szene = "studio-hinten-unten"; Schema = "weiss";   Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "studio-hinten-unten-weiss.png" },
    @{ Szene = "studio-unten";        Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "studio-unten-graphit.png" },
    # Nahaufnahmen (2400x1600)
    @{ Szene = "nah-display-knopf";   Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "nah-display-knopf.png" },
    @{ Szene = "nah-fuge-platte";     Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "nah-fuge-platte.png" },
    @{ Szene = "nah-fuge-front";      Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "nah-fuge-front.png" },
    @{ Szene = "nah-drehknopf";       Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "nah-drehknopf.png" },
    @{ Szene = "nah-usb-offen";       Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "nah-usb-offen.png" },
    @{ Szene = "nah-usb-kabel";       Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "nah-usb-kabel.png" },
    # Explosionsbild (2400x2400 quadratisch, formatfuellend, heller Grund, Hilfslinien)
    @{ Szene = "explosion";           Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x2400"; Datei = "explosion.png" },
    # Marketingbilder in moderner Kueche
    @{ Szene = "kueche-abwiegen";     Schema = "graphit"; Bild = "kochen-ziel.png";           Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "kueche-abwiegen.png" },
    @{ Szene = "kueche-rezept";       Schema = "graphit"; Bild = "kochen-ziel-getroffen.png"; Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "kueche-rezept.png" },
    @{ Szene = "kueche-schraeg-oben"; Schema = "graphit"; Bild = "kochen-text-foto.png";      Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "kueche-schraeg-oben.png" },
    @{ Szene = "kueche-beide-farben"; Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "kueche-beide-farben.png" },
    @{ Szene = "kueche-hochformat";   Schema = "graphit"; Bild = "kochen-ziel.png";           Bild2 = "vorrat.png"; Res = "1500x2666"; Datei = "kueche-hochformat.png" },
    @{ Szene = "kueche-breit-16x9";   Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2560x1440"; Datei = "kueche-breit-16x9.png" },
    # Alu- und Steinplatte
    @{ Szene = "studio-dreiviertel";  Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "studio-dreiviertel-graphit-alu.png";   Platte = "alu" },
    @{ Szene = "studio-dreiviertel";  Schema = "weiss";   Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "studio-dreiviertel-weiss-alu.png";     Platte = "alu" },
    @{ Szene = "studio-dreiviertel";  Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "studio-dreiviertel-graphit-stein.png"; Platte = "stein" },
    @{ Szene = "studio-seite";        Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "studio-seite-graphit-stein.png";       Platte = "stein" },
    @{ Szene = "nah-fuge-platte";     Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "nah-fuge-platte-alu.png";              Platte = "alu" },
    @{ Szene = "nah-fuge-platte";     Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "nah-fuge-platte-stein.png";            Platte = "stein" },
    @{ Szene = "kueche-abwiegen";     Schema = "graphit"; Bild = "kochen-ziel.png";           Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "kueche-abwiegen-stein.png";            Platte = "stein" },
    # Metallhaube (316L, glasperlgestrahlt) mit schwarzem Stirnteil
    @{ Szene = "studio-dreiviertel";  Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "metall-studio-dreiviertel-alu.png";    Platte = "alu";   Haube = "metall" },
    @{ Szene = "studio-dreiviertel";  Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "metall-studio-dreiviertel-stein.png";  Platte = "stein"; Haube = "metall" },
    @{ Szene = "nah-fuge-metall";     Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "metall-nah-fuge.png";                                    Haube = "metall" },
    @{ Szene = "studio-hinten-unten"; Schema = "graphit"; Bild = "wiegen.png";                Bild2 = "vorrat.png"; Res = "2400x1600"; Datei = "metall-studio-hinten-unten.png";                         Haube = "metall" }
)

# Alte, nicht mehr definierte Bilder aus renderings\bilder\ entfernen
$Erwartet = @{}
foreach ($a in $Auftraege) { $Erwartet[$a.Datei] = $true }
Get-ChildItem -Path $BilderDir -Filter "*.png" -ErrorAction SilentlyContinue | ForEach-Object {
    if (-not $Erwartet.ContainsKey($_.Name)) {
        Remove-Item -Force $_.FullName
        Write-Host "Altes Bild geloescht: $($_.Name)"
    }
}

$Zeiten = @()
$GesamtStart = Get-Date
$Nr = 0

foreach ($a in $Auftraege) {
    $Nr++
    $Ziel = Join-Path $BilderDir $a.Datei
    $Platte = if ($a.Platte) { $a.Platte } else { "petg" }
    $Haube = if ($a.Haube) { $a.Haube } else { "petg" }
    Write-Host ("[{0,2}/{1}] Rendere {2} ({3}, {4}, {5} spp) ..." -f $Nr, $Auftraege.Count, $a.Datei, $a.Schema, $a.Res, $Samples)
    $t0 = Get-Date
    # Windows PowerShell 5.1 macht aus jeder stderr-Zeile einen Fehler; Blender warnt dort nur.
    $ErrorActionPreference = "Continue"
    & $Blender -b --factory-startup -P $SzeneSkript -- `
        --szene $a.Szene `
        --schema $a.Schema `
        --variante $Variante `
        --platte $Platte `
        --haube $Haube `
        --bildschirm $a.Bild `
        --bildschirm2 $a.Bild2 `
        --aufloesung $a.Res `
        --samples $Samples `
        --ausgabe $Ziel 2>&1 | Select-String "FERTIG"
    $ErrorActionPreference = "Stop"
    if ($LASTEXITCODE -ne 0) { throw "Blender fehlgeschlagen bei $($a.Datei) (Exit $LASTEXITCODE)" }
    $sek = [math]::Round(((Get-Date) - $t0).TotalSeconds, 1)
    $Zeiten += [pscustomobject]@{
        datei      = $a.Datei
        szene      = $a.Szene
        schema     = $a.Schema
        aufloesung = $a.Res
        samples    = $Samples
        sekunden   = $sek
    }
}

$GesamtSek = [math]::Round(((Get-Date) - $GesamtStart).TotalSeconds, 1)
$Zeiten | ConvertTo-Json -Depth 3 | Set-Content -Encoding UTF8 (Join-Path $BuildDir "zeiten.json")
Write-Host ("Alle {0} Bilder fertig in {1} s." -f $Auftraege.Count, $GesamtSek)
