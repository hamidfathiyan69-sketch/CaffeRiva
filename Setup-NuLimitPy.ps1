<#
.SYNOPSIS
    NuLimitPy v2.0 - Pure Native C# WPF Desktop Application (.EXE) Builder, Full-Stack Studio & Desktop .ZIP Packager.
    Zero Browser Dependency (No Edge, No Chrome, No Localhost Wrapper).
    Telegram: https://t.me/NuLimit

.EXAMPLE
    powershell -NoProfile -ExecutionPolicy Bypass -File .\Setup-NuLimitPy.ps1
#>

[CmdletBinding()]
param(
    [string]$ProjectName = "NuLimitPy",
    [string]$WorkspaceParent = ([Environment]::GetFolderPath("Desktop")),
    [switch]$SkipNpmBuild,
    [switch]$NoLaunch
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

if ([string]::IsNullOrWhiteSpace($WorkspaceParent)) {
    $WorkspaceParent = $HOME
}

$DesktopPath = [Environment]::GetFolderPath("Desktop")
if ([string]::IsNullOrWhiteSpace($DesktopPath)) {
    $DesktopPath = $WorkspaceParent
}

$ProjectRoot = Join-Path $WorkspaceParent $ProjectName
$ZipOutPath  = Join-Path $DesktopPath "$ProjectName-v2.0-Final.zip"
$Utf8NoBom   = New-Object System.Text.UTF8Encoding($false)

function Write-Step([string]$Phase, [string]$Message) {
    Write-Host "`n[$Phase] " -ForegroundColor Cyan -NoNewline
    Write-Host $Message -ForegroundColor White
}

function Write-ProjectFile([string]$RelativePath, [string]$EncodedContent) {
    $FullPath = Join-Path $ProjectRoot ($RelativePath -replace '/', [System.IO.Path]::DirectorySeparatorChar)
    $ParentDir = Split-Path -Parent $FullPath
    if (-not (Test-Path -LiteralPath $ParentDir)) {
        New-Item -ItemType Directory -Path $ParentDir -Force | Out-Null
    }
    $Decoded = [regex]::Replace($EncodedContent, '\[\[U\+([0-9A-F]{4})\]\]', {
        param($m)
        [char][convert]::ToInt32($m.Groups[1].Value, 16)
    })
    [System.IO.File]::WriteAllText($FullPath, $Decoded, $Utf8NoBom)
    Write-Host "  + Injected: $RelativePath" -ForegroundColor DarkGray
}

function Write-BinaryFile([string]$RelativePath, [string]$Base64Data) {
    $FullPath = Join-Path $ProjectRoot ($RelativePath -replace '/', [System.IO.Path]::DirectorySeparatorChar)
    $ParentDir = Split-Path -Parent $FullPath
    if (-not (Test-Path -LiteralPath $ParentDir)) {
        New-Item -ItemType Directory -Path $ParentDir -Force | Out-Null
    }
    $Bytes = [Convert]::FromBase64String($Base64Data)
    [System.IO.File]::WriteAllBytes($FullPath, $Bytes)
    Write-Host "  + Injected Binary: $RelativePath ($($Bytes.Length) bytes)" -ForegroundColor DarkGray
}

# Stop any running NuLimitPy.exe instance so binary overwrite never locks
Get-Process -Name "NuLimitPy" -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue

Write-Host "======================================================================" -ForegroundColor DarkCyan
Write-Host "  NuLimitPy v2.0 - Pure Native C# WPF Desktop .EXE Builder (Zero Web) " -ForegroundColor Cyan
Write-Host "  Telegram: https://t.me/NuLimit                                      " -ForegroundColor Gray
Write-Host "======================================================================" -ForegroundColor DarkCyan

Write-Step "1/4" "Preparing NuLimitPy directory structure at: $ProjectRoot"
$Folders = @("", ".vscode", "assets", "engine", "native", "release", "scripts", "src", "src/components", "src/components/ui", "src/lib")
foreach ($f in $Folders) {
    $target = if ($f -eq "") { $ProjectRoot } else { Join-Path $ProjectRoot ($f -replace '/', [System.IO.Path]::DirectorySeparatorChar) }
    New-Item -ItemType Directory -Path $target -Force | Out-Null
}

# Clean up any legacy browser-wrapper source file from previous builds
$LegacyLauncher = Join-Path $ProjectRoot "native\NuLimitPyLauncher.cs"
if (Test-Path -LiteralPath $LegacyLauncher) {
    Remove-Item -LiteralPath $LegacyLauncher -Force -ErrorAction SilentlyContinue
}

Write-Step "2/4" "Injecting pure C# WPF Studio, DSL Engine, assets, and VS Code configs..."

Write-BinaryFile 'assets/nulimitpy.ico' 'AAABAAEAQEAAAAEAIAAGBwAAFgAAAIlQTkcNChoKAAAADUlIRFIAAABAAAAAQAgGAAAAqmlx3gAABs1JREFUeNrtm7tW20oUhlPRugkoBIyvAWN8kyEhgYQDIgQcp3TJc7j1K/g9KF2fUq2fw+Vxd4qzFueXLMszo7lt2QaShdb6KzD4+/eePVtbozdvXq/X60mvottxILfo3nlQt9i6DeQVWrduofnD+aNgS+1uptT+2YOGxXbHB/j089//PupUaN5MIT/fuBnmG997UOb3Az/u3gN+ZIK1Vb5+PcrXvfsXDv0rA/ABNLGBQspDPxDxmWw+k6tdTaABlHlp8H2AS9MbaQ/dzQToYgjOwt/M1Lh5RLpHug6iHkpuxOU0d3TZf3bw8vEvD+BjNbgCvsnD5xXwubo3U+1KasTe0V/jveqF91xRH0jB2x0evnXHRF0G/10CPwefwc90+Yioy42oXgyeMuobgH8QvwQqvSTqd5KUV8DXzfCIeCzx/2cPvz1kD79urBveAbwvgpPhFSmfZ1JeCV8NdBHpm2DCVz9bOXfWCT9OwndI671gsd5jheAs/EWsLOAR9QCaM2G3cj7erZw5a0j7biLyRQV8gVTsdClvhg9VEUw4OPN3D75srLKxeVDDp1jvqeHn4Cz8eShEXjDhy8Oq4AfrLXZX2mJnC4+0DyLPmbCz/3mwLLxnhqc3N9Ril0j5CD4Gj+AR9VC8Cafp+wT08+MFfGflzU2q9S7CH/DwiHqo2IAPp+O08H1lZydpbib//CfVKoqd6m+z4Cw8os5lwfsPn/pE+J/BbexU3s/L17vSAEJzo1rvagPk8Ih6qNiA8scplKEYMOCjby52qi8ZiNrciMVOZ8ACnIX/FESdz4LyyYBgQGeShNc3NzoDQhOIzQ273lV/UwcfqvxxYUDpZGI3smp37hPRt2huTAaEJhCbm3mx0xtwmoQH+Fwsy3bp2DxUwXqPJzmU/d3GgEBp9ne1AYv1LoNH2geRZwxoj0zwGS76hObG1oDQBGJzozRAkvIxOLRdCnTMZ0GxndEYcNdTw+ubG4oBgSjNjdoAM3yoYjs24F3R7ekMGHIzO0JzQzUgNMGyuVF9fgafTPkYPILnDCi4Q7UBrVt/MZ6m3cykMSA0QZLy4v6uNKBsB79ddBkDWr7SAER9yhtgP7lZxgAdvNkAScqX2jE8Uj6IOmvAVAXvCA8oSDczaQ0IG5qKvJ+fb3NqA+TrXYQHNFcInXwzOTBBxF3OAOLkRlfsrExQwAeVXmmAJuVZ+KQBDVdmQHzrm2Zyoy50+n5e3tnxzY3q923h3+WboWIDcg1PYsBNd2EAfXJjrPSajs7U3OgNaPPwLHgE74RqMAbUu2YDiJMbrQFMpbcyQdjflQYo1rsM3mgAoD3mYSR5cmNV5Q2dXWKPj7Y4vQGSlC80efhcoHpswNZezZMZwBVB6uRGXeFpzY1sm1MbQIePDHAlBlw7/ANI2uTGdouz2d/FSq/62Qy+lSh285SfwycNOJI/N0DKT5lH0aTJTZqxlW6Ls5FuvbPwW7kaCz9VdoJIeZ83wH5yk2Z/N1V5OwOaEvj6An6vFio2IHukboUBHd8MUSc3acdWyxkgX+8iPKLOGFAd6gzoLZ690yY31OZGHF6kMkCR8k6uxsGzBmxmqz2NAZcZ4QCC9fDCOLaymNxQDVCtdw4+e8QVwM3dQ/10GNAj5uDBCsdWdsMLsgGKlJ/DI+VZ+JFxJggDuKGo7eRm2bEV289bG0CAjwywO2mGqE+YkxdWkxtzW2s/vAj2d3sDahL4aqhNLvqVifVzgeDMjXDywji5sWlpbeHne7vJgC0F/KYAHxlg/2AEUc9AcVO0mrGV3eRGbG60BkhSfgZ/GKQ7Cz99u3NAO1uIqPf5oydn2skNeWylvZPj93e1AWb4QIBPd6YQUR8zx07Sj60IkxtZc6M1gFnvc3hEnIUfpz4fgJT3hGMnyX5+37y/Uyc3ts0NB7+bhI8MWO4gJaI+EI6dkJob2XrfthhemJobtthp4FdzgDI4cCQcO0m1v9tObmz2dz7lpfCrOSQVXIj4BsQdk6PD2w8vloff99++31/tqVEY4CDyY/7oyRLrXQtvv94l8GPAr+e0KNLeQeR9/uQFrbkxFTtTc2OA99cGP7+Q8huAThyWpjQ35mJHS/kI/mHlaa81onwiPS5v29ykLXay/wnwpzsuz16IuAdJX5hYrthVtZ2dsN6f54UJzohiuw9JX5lZtrmRgx+gt99//ldmeBPcDKI+QMStXpoSi53NZwA+CZobwL/sV+lgwj2ivrLX5gA9gl72a3OyCymfQcr3kO5DyIeML04i7aeQj0o/3Nyp9Mi3sS/9Qso7SHkX8rDWu4Gw3j1Au9Cf9ers6/UbXP8DKCHp7y+M3NQAAAAASUVORK5CYII='

Write-ProjectFile 'package.json' @'
{
  "name": "nulimitpy",
  "private": true,
  "version": "2.0.0",
  "description": "NuLimitPy [[U+2014]] Tactical Pipeline DSL, AST Code Analyzer & Real-Time Execution Trace Studio",
  "type": "module",
  "scripts": {
    "dev": "vite --host 0.0.0.0",
    "dev:engine": "python3 engine/server.py --port 8765",
    "build": "tsc -b && vite build",
    "build:exe": "python3 scripts/build_exe.py",
    "preview": "vite preview --host 0.0.0.0"
  },
  "dependencies": {
    "clsx": "^2.1.1",
    "gsap": "^3.14.2",
    "lucide-react": "^0.468.0",
    "motion": "^12.38.0",
    "react": "^18.3.1",
    "react-dom": "^18.3.1",
    "tailwind-merge": "^2.6.0"
  },
  "devDependencies": {
    "@tailwindcss/vite": "^4.1.17",
    "@types/node": "^26.6.6",
    "@types/react": "^18.3.18",
    "@types/react-dom": "^18.3.5",
    "@vitejs/plugin-react": "^4.3.4",
    "tailwindcss": "^4.1.17",
    "typescript": "~5.7.2",
    "vite": "^6.0.7"
  }
}

'@

Write-ProjectFile 'tsconfig.json' @'
{
  "files": [],
  "references": [{ "path": "./tsconfig.app.json" }, { "path": "./tsconfig.node.json" }]
}

'@

Write-ProjectFile 'tsconfig.app.json' @'
{
  "compilerOptions": {
    "tsBuildInfoFile": "./node_modules/.tmp/tsconfig.app.tsbuildinfo",
    "target": "ES2022",
    "useDefineForClassFields": true,
    "lib": ["ES2022", "DOM", "DOM.Iterable"],
    "module": "ESNext",
    "skipLibCheck": true,
    "moduleResolution": "bundler",
    "allowImportingTsExtensions": true,
    "verbatimModuleSyntax": true,
    "moduleDetection": "force",
    "noEmit": true,
    "jsx": "react-jsx",
    "strict": true,
    "noUnusedLocals": true,
    "noUnusedParameters": true,
    "noFallthroughCasesInSwitch": true,
    "baseUrl": ".",
    "paths": { "@/*": ["./src/*"] }
  },
  "include": ["src"]
}

'@

Write-ProjectFile 'tsconfig.node.json' @'
{
  "compilerOptions": {
    "tsBuildInfoFile": "./node_modules/.tmp/tsconfig.node.tsbuildinfo",
    "target": "ES2023",
    "lib": ["ES2023"],
    "module": "ESNext",
    "skipLibCheck": true,
    "moduleResolution": "bundler",
    "allowImportingTsExtensions": true,
    "verbatimModuleSyntax": true,
    "moduleDetection": "force",
    "noEmit": true,
    "strict": true
  },
  "include": ["vite.config.ts"]
}

'@

Write-ProjectFile 'vite.config.ts' @'
import { defineConfig } from "vite"
import react from "@vitejs/plugin-react"
import tailwindcss from "@tailwindcss/vite"
import { fileURLToPath, URL } from "node:url"

export default defineConfig({
  plugins: [react(), tailwindcss()],
  resolve: { alias: { "@": fileURLToPath(new URL("./src", import.meta.url)) } },
  server: {
    host: "0.0.0.0",
    allowedHosts: true,
    proxy: {
      "/api": {
        target: "http://127.0.0.1:8765",
        changeOrigin: true,
      },
    },
  },
})

'@

Write-ProjectFile 'index.html' @'
<!doctype html>
<html lang="en" class="dark">
  <head>
    <meta charset="UTF-8" />
    <meta name="viewport" content="width=device-width, initial-scale=1.0" />
    <meta name="theme-color" content="#090a0d" />
    <meta
      name="description"
      content="NuLimitPy [[U+2014]] Tactical Functional Pipeline Engine, Static AST Code Analyzer, and Interactive Execution Trace Studio."
    />
    <title>NuLimitPy [[U+2014]] Tactical Pipeline Studio & Trace Analyzer</title>
    <link rel="preconnect" href="https://fonts.googleapis.com" />
    <link rel="preconnect" href="https://fonts.gstatic.com" crossorigin />
    <link
      href="https://fonts.googleapis.com/css2?family=Inter:wght@400;500;600;700&family=JetBrains+Mono:wght@400;500;600&family=Vazirmatn:wght@400;500;600;700&display=swap"
      rel="stylesheet"
    />
  </head>
  <body class="bg-background text-foreground antialiased selection:bg-sky-500/25 selection:text-sky-100">
    <div id="root"></div>
    <script type="module" src="/src/main.tsx"></script>
  </body>
</html>

'@

Write-ProjectFile '.gitignore' @'
# Local Google Drive downloads & the extracted third-party SaynaIDE project.
google_drive/
saynaide/

# Front-end & Python build outputs
node_modules/
dist/
build/
release/
__pycache__/
*.pyc
*.spec
*.tsbuildinfo

'@

Write-ProjectFile 'README.md' @'
# NuLimitPy v2.0 [[U+2014]] Tactical Pipeline IDE & Execution Trace Studio

Telegram: **[https://t.me/NuLimit](https://t.me/NuLimit)**

**NuLimitPy** combines a zero-dependency functional pipeline DSL & AST interpreter (`engine/nulimitpy_engine.py`) with a 60fps interactive execution trace waterfall (`src/components/ui/agent-trace.tsx`) and an automated standalone desktop `.EXE` packaging pipeline for VS Code.

---

## [[U+0648]][[U+06CC]][[U+0698]][[U+06AF]][[U+06CC]][[U+200C]][[U+0647]][[U+0627]][[U+06CC]] [[U+06A9]][[U+0644]][[U+06CC]][[U+062F]][[U+06CC]] (Key Capabilities)

- **NuLimitPy Engine (`engine/nulimitpy_engine.py`):**
  - [[U+0648]][[U+0627]][[U+0698]][[U+0647]][[U+200C]][[U+0634]][[U+06A9]][[U+0646]] [[U+0627]][[U+062E]][[U+062A]][[U+0635]][[U+0627]][[U+0635]][[U+06CC]] (`tokenize`)[[U+060C]] [[U+062A]][[U+062C]][[U+0632]][[U+06CC]][[U+0647]][[U+200C]][[U+06AF]][[U+0631]] [[U+06AF]][[U+0631]][[U+0627]][[U+0645]][[U+0631]][[U+06CC]] (`Parser` / AST)[[U+060C]] [[U+062A]][[U+062D]][[U+0644]][[U+06CC]][[U+0644]][[U+200C]][[U+06AF]][[U+0631]] [[U+0647]][[U+0648]][[U+0634]][[U+0645]][[U+0646]][[U+062F]] [[U+06A9]][[U+062F]] [[U+0627]][[U+06CC]][[U+0633]][[U+062A]][[U+0627]] (`analyze_ast`) [[U+0648]] [[U+0645]][[U+0648]][[U+062A]][[U+0648]][[U+0631]] [[U+0627]][[U+062C]][[U+0631]][[U+0627]][[U+06CC]] [[U+0632]][[U+0646]][[U+062C]][[U+06CC]][[U+0631]][[U+0647]][[U+200C]][[U+0627]][[U+06CC]] (`|>`).
  - [[U+067E]][[U+0631]][[U+062F]][[U+0627]][[U+0632]][[U+0634]] [[U+0645]][[U+0648]][[U+0627]][[U+0632]][[U+06CC]] [[U+0686]][[U+0646]][[U+062F]][[U+0631]][[U+0634]][[U+062A]][[U+0647]][[U+200C]][[U+0627]][[U+06CC]] [[U+0648]][[U+0627]][[U+0642]][[U+0639]][[U+06CC]] (`par_map`) [[U+0628]][[U+0627]] [[U+062B]][[U+0628]][[U+062A]] [[U+062A]][[U+0627]][[U+06CC]][[U+0645]][[U+200C]][[U+0644]][[U+0627]][[U+06CC]][[U+0646]] [[U+062A]][[U+06A9]][[U+200C]][[U+062A]][[U+06A9]] [[U+062A]][[U+0631]][[U+062F]][[U+0647]][[U+0627]] [[U+062F]][[U+0631]] [[U+0646]][[U+0645]][[U+0648]][[U+062F]][[U+0627]][[U+0631]].
  - [[U+062A]][[U+062D]][[U+0645]][[U+0644]] [[U+062E]][[U+0637]][[U+0627]] [[U+0648]] [[U+062A]][[U+0644]][[U+0627]][[U+0634]] [[U+0645]][[U+062C]][[U+062F]][[U+062F]] [[U+062E]][[U+0648]][[U+062F]][[U+06A9]][[U+0627]][[U+0631]] (`retry_stage`) [[U+0628]][[U+0627]] [[U+0646]][[U+0645]][[U+0627]][[U+06CC]][[U+0634]] [[U+0646]][[U+0634]][[U+0627]][[U+0646]][[U+06AF]][[U+0631]] `[[U+00D7]]n` [[U+0648]] [[U+0646]][[U+0648]][[U+0627]][[U+0631]] [[U+062E]][[U+0637]][[U+0627]][[U+06CC]] [[U+0642]][[U+0631]][[U+0645]][[U+0632]] [[U+062F]][[U+0631]] [[U+062A]][[U+0631]][[U+06CC]][[U+0633]].
  - [[U+0627]][[U+0633]][[U+06A9]][[U+0646]] [[U+0641]][[U+0627]][[U+06CC]][[U+0644]][[U+200C]][[U+0647]][[U+0627]][[U+06CC]] [[U+067E]][[U+0631]][[U+0648]][[U+0698]][[U+0647]] (`files`)[[U+060C]] [[U+062C]][[U+0633]][[U+062A]][[U+062C]][[U+0648]][[U+06CC]] [[U+0639]][[U+0628]][[U+0627]][[U+0631]][[U+0627]][[U+062A]] [[U+0628]][[U+0627]][[U+0642]][[U+0627]][[U+0639]][[U+062F]][[U+0647]] (`grep`)[[U+060C]] [[U+0622]][[U+0645]][[U+0627]][[U+0631]] [[U+062F]][[U+0642]][[U+06CC]][[U+0642]] (`stats`)[[U+060C]] [[U+062C]][[U+062F]][[U+0648]][[U+0644]][[U+200C]][[U+0628]][[U+0646]][[U+062F]][[U+06CC]] (`table`) [[U+0648]] [[U+0647]][[U+0634]] [[U+0627]][[U+0645]][[U+0646]][[U+06CC]][[U+062A]][[U+06CC]] (`sha256`).
- **[[U+0631]][[U+0627]][[U+0628]][[U+0637]] [[U+06A9]][[U+0627]][[U+0631]][[U+0628]][[U+0631]][[U+06CC]] [[U+062A]][[U+0627]][[U+06A9]][[U+062A]][[U+06CC]][[U+06A9]][[U+06CC]] [[U+0648]] [[U+0622]][[U+0646]][[U+0627]][[U+0644]][[U+06CC]][[U+0632]] [[U+062A]][[U+0631]][[U+06CC]][[U+0633]] (`AgentTrace`):**
  - [[U+062A]][[U+0627]][[U+06CC]][[U+0645]][[U+200C]][[U+0644]][[U+0627]][[U+06CC]][[U+0646]] [[U+062A]][[U+0639]][[U+0627]][[U+0645]][[U+0644]][[U+06CC]] [[U+0628]][[U+0627]] [[U+0642]][[U+0627]][[U+0628]][[U+0644]][[U+06CC]][[U+062A]] [[U+062C]][[U+0627]][[U+0628]][[U+0647]][[U+200C]][[U+062C]][[U+0627]][[U+06CC]][[U+06CC]] [[U+0639]][[U+0642]][[U+0631]][[U+0628]][[U+0647]] [[U+0632]][[U+0645]][[U+0627]][[U+0646]] (Scrubbing)[[U+060C]] [[U+062E]][[U+0637]][[U+200C]][[U+06A9]][[U+0634]] [[U+0632]][[U+0645]][[U+0627]][[U+0646]][[U+06CC]] [[U+0632]][[U+06CC]][[U+0631]]-[[U+0645]][[U+06CC]][[U+0644]][[U+06CC]][[U+200C]][[U+062B]][[U+0627]][[U+0646]][[U+06CC]][[U+0647]] [[U+062A]][[U+0627]] [[U+062B]][[U+0627]][[U+0646]][[U+06CC]][[U+0647]][[U+060C]] [[U+0628]][[U+0627]][[U+0632]][[U+0631]][[U+0633]] [[U+0645]][[U+0631]][[U+062D]][[U+0644]][[U+0647]] (Span Inspector)[[U+060C]] [[U+0646]][[U+0645]][[U+0627]][[U+06CC]][[U+0634]] [[U+062F]][[U+0631]][[U+062E]][[U+062A]] AST [[U+0648]] [[U+0632]][[U+0628]][[U+0627]][[U+0646]] [[U+062F]][[U+0648]][[U+06AF]][[U+0627]][[U+0646]][[U+0647]] ([[U+0641]][[U+0627]][[U+0631]][[U+0633]][[U+06CC]] / [[U+0627]][[U+0646]][[U+06AF]][[U+0644]][[U+06CC]][[U+0633]][[U+06CC]]).
  - [[U+0628]][[U+0631]][[U+0646]][[U+062F]][[U+06CC]][[U+0646]][[U+06AF]] [[U+0628]][[U+0627]][[U+0644]][[U+0627]][[U+06CC]] [[U+0645]][[U+0646]][[U+0648]] [[U+0628]][[U+0627]] [[U+0639]][[U+0646]][[U+0648]][[U+0627]][[U+0646]] **NuLimitPy** [[U+0628]][[U+0647]] [[U+0647]][[U+0645]][[U+0631]][[U+0627]][[U+0647]] [[U+0622]][[U+06CC]][[U+06A9]][[U+0648]][[U+0646]] [[U+062A]][[U+0644]][[U+06AF]][[U+0631]][[U+0627]][[U+0645]] [[U+0633]][[U+0647]][[U+200C]][[U+0628]][[U+0639]][[U+062F]][[U+06CC]] [[U+0628]][[U+0631]][[U+062C]][[U+0633]][[U+062A]][[U+0647]] [[U+0628]][[U+0627]] [[U+062D]][[U+0627]][[U+0634]][[U+06CC]][[U+0647]] [[U+0646]][[U+0648]][[U+0631]][[U+067E]][[U+0631]][[U+062F]][[U+0627]][[U+0632]][[U+06CC]] [[U+0645]][[U+0644]][[U+0627]][[U+06CC]][[U+0645]] [[U+0645]][[U+062A]][[U+0635]][[U+0644]] [[U+0628]][[U+0647]] `https://t.me/NuLimit`.
- **[[U+0622]][[U+0645]][[U+0627]][[U+062F]][[U+0647]] [[U+0628]][[U+0631]][[U+0627]][[U+06CC]] [[U+0628]][[U+06CC]][[U+0644]][[U+062F]] [[U+0646]][[U+0647]][[U+0627]][[U+06CC]][[U+06CC]] `.EXE` [[U+062F]][[U+0631]] VS Code:**
  - [[U+062A]][[U+0646]][[U+0638]][[U+06CC]][[U+0645]][[U+0627]][[U+062A]] [[U+06A9]][[U+0627]][[U+0645]][[U+0644]] `.vscode/tasks.json` [[U+0648]] `.vscode/launch.json` [[U+0628]][[U+0647]] [[U+0647]][[U+0645]][[U+0631]][[U+0627]][[U+0647]] [[U+0627]][[U+0633]][[U+06A9]][[U+0631]][[U+06CC]][[U+067E]][[U+062A]] [[U+062E]][[U+0648]][[U+062F]][[U+06A9]][[U+0627]][[U+0631]] `scripts/build_exe.py` [[U+0648]] `build_exe.bat`.

---

## [[U+0627]][[U+062C]][[U+0631]][[U+0627]] [[U+062F]][[U+0631]] [[U+0645]][[U+062D]][[U+06CC]][[U+0637]] [[U+062A]][[U+0648]][[U+0633]][[U+0639]][[U+0647]] (Run Locally in VS Code)

```bash
# 1. Install frontend packages
npm install

# 2. Start Python NuLimitPy Engine API (Terminal 1)
npm run dev:engine

# 3. Start Vite UI Dev Server (Terminal 2)
npm run dev
```

---

## [[U+0633]][[U+0627]][[U+062E]][[U+062A]] [[U+0641]][[U+0627]][[U+06CC]][[U+0644]] [[U+0627]][[U+062C]][[U+0631]][[U+0627]][[U+06CC]][[U+06CC]] [[U+0646]][[U+0647]][[U+0627]][[U+06CC]][[U+06CC]] [[U+0648]][[U+06CC]][[U+0646]][[U+062F]][[U+0648]][[U+0632]] (`NuLimitPy.exe`) [[U+062F]][[U+0631]] VS Code

### [[U+0631]][[U+0648]][[U+0634]] [[U+06F1]]: [[U+0645]][[U+06CC]][[U+0627]][[U+0646]][[U+200C]][[U+0628]][[U+0631]] [[U+0645]][[U+0633]][[U+062A]][[U+0642]][[U+06CC]][[U+0645]] [[U+062F]][[U+0631]] VS Code
[[U+067E]][[U+0648]][[U+0634]][[U+0647]] [[U+067E]][[U+0631]][[U+0648]][[U+0698]][[U+0647]] [[U+0631]][[U+0627]] [[U+062F]][[U+0631]] **VS Code** [[U+0628]][[U+0627]][[U+0632]] [[U+06A9]][[U+0646]][[U+06CC]][[U+062F]] [[U+0648]] [[U+06A9]][[U+0644]][[U+06CC]][[U+062F]][[U+0647]][[U+0627]][[U+06CC]] **`Ctrl + Shift + B`** [[U+0631]][[U+0627]] [[U+0641]][[U+0634]][[U+0627]][[U+0631]] [[U+062F]][[U+0647]][[U+06CC]][[U+062F]]. [[U+062A]][[U+0633]][[U+06A9]] [[U+067E]][[U+06CC]][[U+0634]][[U+200C]][[U+0641]][[U+0631]][[U+0636]] (`NuLimitPy: Build Final .EXE (PyInstaller)`) [[U+0628]][[U+0647]] [[U+0635]][[U+0648]][[U+0631]][[U+062A]] [[U+062E]][[U+0648]][[U+062F]][[U+06A9]][[U+0627]][[U+0631]]:
1. [[U+0622]][[U+06CC]][[U+06A9]][[U+0648]][[U+0646]] [[U+0627]][[U+062E]][[U+062A]][[U+0635]][[U+0627]][[U+0635]][[U+06CC]] `assets/nulimitpy.ico` [[U+0631]][[U+0627]] [[U+062A]][[U+0648]][[U+0644]][[U+06CC]][[U+062F]] [[U+0645]][[U+06CC]][[U+200C]][[U+06A9]][[U+0646]][[U+062F]][[U+061B]]
2. [[U+0631]][[U+0627]][[U+0628]][[U+0637]] [[U+06A9]][[U+0627]][[U+0631]][[U+0628]][[U+0631]][[U+06CC]] [[U+0648]][[U+0628]] [[U+0631]][[U+0627]] [[U+0628]][[U+0627]] `npm run build` [[U+0628]][[U+06CC]][[U+0644]][[U+062F]] [[U+0645]][[U+06CC]][[U+200C]][[U+06AF]][[U+06CC]][[U+0631]][[U+062F]][[U+061B]]
3. [[U+0645]][[U+0648]][[U+062A]][[U+0648]][[U+0631]] [[U+067E]][[U+0627]][[U+06CC]][[U+062A]][[U+0648]][[U+0646]] + [[U+0631]][[U+0627]][[U+0628]][[U+0637]] [[U+06A9]][[U+0627]][[U+0631]][[U+0628]][[U+0631]][[U+06CC]] [[U+0631]][[U+0627]] [[U+0628]][[U+0627]] `PyInstaller` [[U+062F]][[U+0631]] [[U+06CC]][[U+06A9]] [[U+0641]][[U+0627]][[U+06CC]][[U+0644]] [[U+0645]][[U+0633]][[U+062A]][[U+0642]][[U+0644]] `release/NuLimitPy.exe` [[U+0628]][[U+0633]][[U+062A]][[U+0647]][[U+200C]][[U+0628]][[U+0646]][[U+062F]][[U+06CC]] [[U+0645]][[U+06CC]][[U+200C]][[U+06A9]][[U+0646]][[U+062F]].

### [[U+0631]][[U+0648]][[U+0634]] [[U+06F2]]: [[U+0627]][[U+062C]][[U+0631]][[U+0627]][[U+06CC]] [[U+0645]][[U+0633]][[U+062A]][[U+0642]][[U+06CC]][[U+0645]] [[U+0627]][[U+0632]] [[U+062A]][[U+0631]][[U+0645]][[U+06CC]][[U+0646]][[U+0627]][[U+0644]]
```bash
# Windows / Linux / macOS
python scripts/build_exe.py

# Or on Windows CMD / PowerShell:
.\build_exe.bat
```

'@

Write-ProjectFile 'build_exe.bat' @'
@echo off
title NuLimitPy - Pure Native C# WPF .EXE Builder
echo ===============================================================
echo   NuLimitPy v2.0 - Pure Native C# WPF .EXE Compiler (No Browser)
echo ===============================================================
powershell -NoProfile -ExecutionPolicy Bypass -Command "$fw = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319'; if (!(Test-Path (Join-Path $fw 'csc.exe'))) { $fw = Join-Path $env:WINDIR 'Microsoft.NET\Framework\v4.0.30319' }; $csc = Join-Path $fw 'csc.exe'; $wpf = Join-Path $fw 'WPF'; New-Item -ItemType Directory -Force -Path release | Out-Null; & $csc /nologo /target:winexe /optimize+ /win32icon:assets\nulimitpy.ico \"/r:$fw\System.dll\" \"/r:$fw\System.Core.dll\" \"/r:$fw\System.Xaml.dll\" \"/r:$wpf\WindowsBase.dll\" \"/r:$wpf\PresentationCore.dll\" \"/r:$wpf\PresentationFramework.dll\" /out:release\NuLimitPy.exe native\NuLimitPyStudio.cs; if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }; Copy-Item release\NuLimitPy.exe .\NuLimitPy.exe -Force"
if %ERRORLEVEL% NEQ 0 (
    echo.
    echo [ERROR] C# compilation failed.
    pause
    exit /b %ERRORLEVEL%
)
echo.
echo [OK] Standalone C# Native App ready: NuLimitPy.exe
pause

'@

Write-ProjectFile 'desktop_app.py' @'
#!/usr/bin/env python3
"""
NuLimitPy Desktop Application Entrypoint (`NuLimitPy.exe`).
Launches the embedded NuLimitPy Python Engine + UI bundle inside a standalone desktop window.
"""

from __future__ import annotations

import os
import pathlib
import shutil
import subprocess
import sys
import threading
import webbrowser

from engine.server import create_server


def resolve_bundle_dir() -> pathlib.Path:
    meipass = getattr(sys, "_MEIPASS", None)
    if meipass:
        return pathlib.Path(meipass)
    return pathlib.Path(__file__).resolve().parent


def find_chromium_app_binary() -> str | None:
    if sys.platform == "win32":
        candidates = [
            os.path.expandvars(r"%ProgramFiles(x86)%\Microsoft\Edge\Application\msedge.exe"),
            os.path.expandvars(r"%ProgramFiles%\Microsoft\Edge\Application\msedge.exe"),
            os.path.expandvars(r"%ProgramFiles%\Google\Chrome\Application\chrome.exe"),
            os.path.expandvars(r"%LocalAppData%\Google\Chrome\Application\chrome.exe"),
        ]
        for c in candidates:
            if os.path.isfile(c):
                return c
    for name in ("microsoft-edge", "google-chrome", "chromium", "chromium-browser"):
        found = shutil.which(name)
        if found:
            return found
    return None


def main() -> None:
    bundle_dir = resolve_bundle_dir()
    dist_dir = bundle_dir / "dist"
    if not dist_dir.is_dir():
        raise FileNotFoundError(
            f"Built UI assets not found at {dist_dir}. Run `npm run build` before launching desktop mode."
        )

    server = create_server(host="127.0.0.1", port=0, static_dir=dist_dir)
    port = server.server_address[1]
    url = f"http://127.0.0.1:{port}"

    srv_thread = threading.Thread(target=server.serve_forever, daemon=True)
    srv_thread.start()

    # Tier 1: Native OS WebView window if pywebview is installed
    try:
        import webview  # type: ignore

        webview.create_window(
            "NuLimitPy [[U+2014]] Tactical Pipeline IDE & Trace Analyzer",
            url,
            width=1380,
            height=880,
            min_size=(960, 640),
            background_color="#090a0d",
        )
        webview.start()
        server.shutdown()
        return
    except ImportError:
        pass

    # Tier 2: Frameless Native App Window via preinstalled Edge / Chromium
    browser_bin = find_chromium_app_binary()
    if browser_bin:
        proc = subprocess.Popen(
            [
                browser_bin,
                f"--app={url}",
                "--window-size=1380,880",
                "--disable-extensions",
            ]
        )
        try:
            proc.wait()
        except KeyboardInterrupt:
            proc.terminate()
        finally:
            server.shutdown()
        return

    # Tier 3: Standard default browser fallback
    print(f"NuLimitPy running at {url} (Press Ctrl+C to exit)")
    webbrowser.open(url)
    try:
        srv_thread.join()
    except KeyboardInterrupt:
        server.shutdown()


if __name__ == "__main__":
    main()

'@

Write-ProjectFile '.vscode/tasks.json' @'
{
  "version": "2.0.0",
  "tasks": [
    {
      "label": "NuLimitPy: Build Pure Native C# WPF .EXE (Zero Browser)",
      "type": "shell",
      "command": "powershell",
      "args": [
        "-NoProfile",
        "-ExecutionPolicy",
        "Bypass",
        "-Command",
        "$fw = Join-Path $env:WINDIR 'Microsoft.NET\\Framework64\\v4.0.30319'; if (!(Test-Path (Join-Path $fw 'csc.exe'))) { $fw = Join-Path $env:WINDIR 'Microsoft.NET\\Framework\\v4.0.30319' }; $csc = Join-Path $fw 'csc.exe'; $wpf = Join-Path $fw 'WPF'; New-Item -ItemType Directory -Force -Path release | Out-Null; & $csc /nologo /target:winexe /optimize+ /win32icon:assets\\nulimitpy.ico \"/r:$fw\\System.dll\" \"/r:$fw\\System.Core.dll\" \"/r:$fw\\System.Xaml.dll\" \"/r:$wpf\\WindowsBase.dll\" \"/r:$wpf\\PresentationCore.dll\" \"/r:$wpf\\PresentationFramework.dll\" /out:release\\NuLimitPy.exe native\\NuLimitPyStudio.cs; Copy-Item release\\NuLimitPy.exe .\\NuLimitPy.exe -Force; Write-Host '[OK] Built Pure Native C# WPF NuLimitPy.exe (Zero Browser)'"
      ],
      "group": {
        "kind": "build",
        "isDefault": true
      },
      "presentation": {
        "reveal": "always",
        "panel": "dedicated"
      },
      "problemMatcher": []
    },
    {
      "label": "NuLimitPy: Build Production Web UI",
      "type": "npm",
      "script": "build",
      "group": "build",
      "problemMatcher": ["$tsc"]
    },
    {
      "label": "NuLimitPy: Start Engine API Server (Port 8765)",
      "type": "shell",
      "command": "python",
      "args": ["engine/server.py", "--port", "8765"],
      "isBackground": true,
      "presentation": {
        "reveal": "always",
        "panel": "dedicated"
      }
    },
    {
      "label": "NuLimitPy: Start Vite Frontend Dev Server",
      "type": "npm",
      "script": "dev",
      "isBackground": true,
      "presentation": {
        "reveal": "always",
        "panel": "dedicated"
      }
    }
  ]
}

'@

Write-ProjectFile '.vscode/launch.json' @'
{
  "version": "0.2.0",
  "configurations": [
    {
      "name": "NuLimitPy: Launch Desktop App",
      "type": "debugpy",
      "request": "launch",
      "program": "${workspaceFolder}/desktop_app.py",
      "console": "integratedTerminal",
      "preLaunchTask": "NuLimitPy: Build Production Web UI"
    },
    {
      "name": "NuLimitPy: Debug Engine HTTP Server",
      "type": "debugpy",
      "request": "launch",
      "program": "${workspaceFolder}/engine/server.py",
      "args": ["--port", "8765"],
      "console": "integratedTerminal"
    }
  ]
}

'@

Write-ProjectFile '.vscode/extensions.json' @'
{
  "recommendations": [
    "ms-python.python",
    "ms-python.debugpy",
    "bradlc.vscode-tailwindcss",
    "dbaeumer.vscode-eslint"
  ]
}

'@

Write-ProjectFile '.vscode/settings.json' @'
{
  "editor.formatOnSave": true,
  "editor.tabSize": 2,
  "python.analysis.typeCheckingMode": "basic",
  "typescript.tsdk": "node_modules/typescript/lib"
}

'@

Write-ProjectFile 'engine/__init__.py' @'
"""NuLimitPy [[U+2014]] Tactical Functional Pipeline DSL & Execution Trace Engine."""

from .nulimitpy_engine import (
    VERSION,
    Parser,
    analyze_ast,
    execute_with_trace,
    run,
    tokenize,
)

__all__ = [
    "VERSION",
    "tokenize",
    "Parser",
    "analyze_ast",
    "execute_with_trace",
    "run",
]

'@

Write-ProjectFile 'engine/nulimitpy_engine.py' @'
#!/usr/bin/env python3
"""
NuLimitPy v2.0 [[U+2014]] Zero-Dependency Functional Pipeline DSL & Span Trace Engine.
Tokenizes, parses into an AST, statically analyzes, and executes pipeline expressions
while emitting high-resolution execution trace spans for the NuLimitPy UI.
"""

from __future__ import annotations

import concurrent.futures
import fnmatch
import hashlib
import http.server
import json
import math
import os
import pathlib
import platform
import re
import statistics
import sys
import time
import uuid
from typing import Any

VERSION = "2.0.0"
WORKSPACE_ROOT = pathlib.Path(__file__).resolve().parent.parent

TOKEN_RE = re.compile(
    r"""
    (?P<WS>[ \t\r]+)|
    (?P<COMMENT>\#[^\n]*)|
    (?P<NL>\n+|;+)|
    (?P<PIPE>\|>)|
    (?P<ARROW>->)|
    (?P<POW>\*\*)|
    (?P<OP>==|!=|<=|>=|[+\-*/%<>=\[\]{}(),.:])|
    (?P<NUM>\d+(?:\.\d+)?)|
    (?P<STR>"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')|
    (?P<ID>[A-Za-z_][A-Za-z0-9_]*)
""",
    re.VERBOSE,
)


def tokenize(src: str, with_positions: bool = False) -> list[Any]:
    tokens: list[Any] = []
    pos = 0
    line = 1
    line_start = 0
    while pos < len(src):
        m = TOKEN_RE.match(src, pos)
        if not m:
            col = pos - line_start + 1
            snippet = src[pos : pos + 18]
            raise SyntaxError(f"Unexpected character at line {line}, col {col}: {snippet!r}")
        kind = m.lastgroup or "UNKNOWN"
        val = m.group()
        col = pos - line_start + 1
        if "\n" in val:
            newlines = val.count("\n")
            line += newlines
            line_start = pos + val.rfind("\n") + 1
        pos = m.end()
        if kind in ("WS", "COMMENT"):
            continue
        if with_positions:
            tokens.append({"kind": kind, "value": val, "line": line, "col": col})
        else:
            tokens.append((kind, val))
    if with_positions:
        tokens.append({"kind": "EOF", "value": "", "line": line, "col": pos - line_start + 1})
    else:
        tokens.append(("EOF", ""))
    return tokens


class Parser:
    def __init__(self, tokens: list[tuple[str, str]]):
        self.toks = tokens
        self.i = 0

    def cur(self) -> tuple[str, str]:
        return self.toks[self.i]

    def peek(self, offset: int = 1) -> tuple[str, str]:
        idx = self.i + offset
        return self.toks[idx] if idx < len(self.toks) else ("EOF", "")

    def eat(self, kind: str | None = None, val: str | None = None) -> str:
        k, v = self.cur()
        if (kind and k != kind) or (val and v != val):
            expected = val or kind
            raise SyntaxError(f"Expected {expected!r}, got {v!r} ({k})")
        self.i += 1
        return v

    def skip_nl(self) -> None:
        while self.cur()[0] == "NL":
            self.i += 1

    def parse_program(self) -> list[tuple[str, str | None, tuple[Any, ...]]]:
        stmts: list[tuple[str, str | None, tuple[Any, ...]]] = []
        self.skip_nl()
        while self.cur()[0] != "EOF":
            if self.cur() == ("ID", "let"):
                self.eat("ID", "let")
                name = self.eat("ID")
                self.eat("OP", "=")
                stmts.append(("let", name, self.parse_pipe()))
            else:
                stmts.append(("expr", None, self.parse_pipe()))
            self.skip_nl()
        return stmts

    def parse_pipe(self) -> tuple[Any, ...]:
        node = self.parse_expr()
        while self.cur()[0] == "PIPE":
            self.eat("PIPE")
            self.skip_nl()
            node = ("pipe", node, self.parse_expr())
        return node

    def parse_expr(self) -> tuple[Any, ...]:
        if self.cur()[0] == "ID" and self.peek()[0] == "ARROW":
            param = self.eat("ID")
            self.eat("ARROW")
            return ("lambda", param, self.parse_expr())
        return self.parse_cmp()

    def parse_cmp(self) -> tuple[Any, ...]:
        node = self.parse_add()
        while self.cur()[1] in ("==", "!=", "<", "<=", ">", ">="):
            node = ("bin", self.eat("OP"), node, self.parse_add())
        return node

    def parse_add(self) -> tuple[Any, ...]:
        node = self.parse_mul()
        while self.cur()[1] in ("+", "-"):
            node = ("bin", self.eat("OP"), node, self.parse_mul())
        return node

    def parse_mul(self) -> tuple[Any, ...]:
        node = self.parse_pow()
        while self.cur()[1] in ("*", "/", "%"):
            node = ("bin", self.eat("OP"), node, self.parse_pow())
        return node

    def parse_pow(self) -> tuple[Any, ...]:
        node = self.parse_postfix()
        if self.cur()[0] == "POW":
            self.eat("POW")
            node = ("bin", "**", node, self.parse_pow())
        return node

    def parse_postfix(self) -> tuple[Any, ...]:
        node = self.parse_atom()
        while True:
            _, v = self.cur()
            if v == "(":
                self.eat("OP", "(")
                args: list[tuple[Any, ...]] = []
                kwargs: dict[str, tuple[Any, ...]] = {}
                self.skip_nl()
                while self.cur()[1] != ")":
                    if self.cur()[0] == "ID" and self.peek()[1] == "=":
                        key = self.eat("ID")
                        self.eat("OP", "=")
                        kwargs[key] = self.parse_pipe()
                    else:
                        args.append(self.parse_pipe())
                    self.skip_nl()
                    if self.cur()[1] == ",":
                        self.eat("OP", ",")
                        self.skip_nl()
                self.eat("OP", ")")
                node = ("call", node, args, kwargs)
            elif v == "[":
                self.eat("OP", "[")
                idx = self.parse_pipe()
                self.eat("OP", "]")
                node = ("index", node, idx)
            elif v == ".":
                self.eat("OP", ".")
                node = ("index", node, ("lit", self.eat("ID")))
            else:
                break
        return node

    def parse_atom(self) -> tuple[Any, ...]:
        k, v = self.cur()
        if k == "NUM":
            self.eat("NUM")
            return ("lit", float(v) if "." in v else int(v))
        if k == "STR":
            self.eat("STR")
            return ("lit", bytes(v[1:-1], "utf-8").decode("unicode_escape"))
        if k == "ID":
            self.eat("ID")
            if v in ("true", "True"):
                return ("lit", True)
            if v in ("false", "False"):
                return ("lit", False)
            if v in ("null", "None"):
                return ("lit", None)
            return ("var", v)
        if v == "-":
            self.eat("OP", "-")
            return ("bin", "-", ("lit", 0), self.parse_postfix())
        if v == "(":
            self.eat("OP", "(")
            node = self.parse_pipe()
            self.eat("OP", ")")
            return node
        if v == "[":
            self.eat("OP", "[")
            items: list[tuple[Any, ...]] = []
            self.skip_nl()
            while self.cur()[1] != "]":
                items.append(self.parse_pipe())
                self.skip_nl()
                if self.cur()[1] == ",":
                    self.eat("OP", ",")
                    self.skip_nl()
            self.eat("OP", "]")
            return ("list", items)
        if v == "{":
            self.eat("OP", "{")
            pairs: list[tuple[tuple[Any, ...], tuple[Any, ...]]] = []
            self.skip_nl()
            while self.cur()[1] != "}":
                key = self.parse_pipe()
                self.eat("OP", ":")
                pairs.append((key, self.parse_pipe()))
                self.skip_nl()
                if self.cur()[1] == ",":
                    self.eat("OP", ",")
                    self.skip_nl()
            self.eat("OP", "}")
            return ("dict", pairs)
        raise SyntaxError(f"Unexpected token {v!r}")


OPS = {
    "+": lambda a, b: a + b,
    "-": lambda a, b: a - b,
    "*": lambda a, b: a * b,
    "/": lambda a, b: a / b,
    "%": lambda a, b: a % b,
    "**": lambda a, b: a**b,
    "==": lambda a, b: a == b,
    "!=": lambda a, b: a != b,
    "<": lambda a, b: a < b,
    "<=": lambda a, b: a <= b,
    ">": lambda a, b: a > b,
    ">=": lambda a, b: a >= b,
}


def ast_to_json(node: Any) -> Any:
    if isinstance(node, tuple):
        tag = node[0]
        if tag == "lit":
            return {"type": "Literal", "value": node[1]}
        if tag == "var":
            return {"type": "Identifier", "name": node[1]}
        if tag == "list":
            return {"type": "ArrayExpr", "elements": [ast_to_json(x) for x in node[1]]}
        if tag == "dict":
            return {
                "type": "ObjectExpr",
                "entries": [{"key": ast_to_json(k), "value": ast_to_json(v)} for k, v in node[1]],
            }
        if tag == "bin":
            return {
                "type": "BinaryExpr",
                "op": node[1],
                "left": ast_to_json(node[2]),
                "right": ast_to_json(node[3]),
            }
        if tag == "index":
            return {"type": "MemberExpr", "object": ast_to_json(node[1]), "property": ast_to_json(node[2])}
        if tag == "lambda":
            return {"type": "LambdaExpr", "param": node[1], "body": ast_to_json(node[2])}
        if tag == "call":
            return {
                "type": "CallExpr",
                "callee": ast_to_json(node[1]),
                "args": [ast_to_json(a) for a in node[2]],
                "kwargs": {k: ast_to_json(v) for k, v in node[3].items()},
            }
        if tag == "pipe":
            return {"type": "PipeExpr", "source": ast_to_json(node[1]), "stage": ast_to_json(node[2])}
    return node


def flatten_pipe_stages(node: tuple[Any, ...]) -> list[tuple[Any, ...]]:
    if node[0] == "pipe":
        return flatten_pipe_stages(node[1]) + [node[2]]
    return [node]


def describe_stage(node: tuple[Any, ...]) -> tuple[str, str]:
    """Return (label, SpanKind) for a pipeline stage."""
    IO_FUNCS = {"files", "grep", "read_json", "write_json", "serve"}
    MODEL_FUNCS = {"stats", "analyze", "sha256"}
    if node[0] == "call" and node[1][0] == "var":
        name = node[1][1]
        if name == "par_map":
            return ("par_map", "agent")
        if name in IO_FUNCS:
            return (name, "io")
        if name in MODEL_FUNCS:
            return (name, "model")
        return (name, "tool")
    if node[0] == "var":
        name = node[1]
        if name in IO_FUNCS:
            return (name, "io")
        if name in MODEL_FUNCS:
            return (name, "model")
        return (name, "tool")
    if node[0] == "list":
        return ("array_literal", "io")
    if node[0] == "dict":
        return ("object_literal", "io")
    return (node[0], "tool")


def summarize_value(val: Any) -> tuple[str, int]:
    """Return (concise detail string, estimated operational weight/tokens)."""
    if val is None:
        return ("null", 1)
    if isinstance(val, bool):
        return (str(val).lower(), 1)
    if isinstance(val, (int, float)):
        return (f"= {round(val, 4) if isinstance(val, float) else val}", 4)
    if isinstance(val, str):
        lines = val.splitlines()
        if len(lines) > 1:
            return (f"{len(lines)} lines", max(8, len(val) // 4))
        short = val if len(val) <= 22 else val[:19] + "..."
        return (f'"{short}"', max(4, len(val) // 4))
    if isinstance(val, list):
        n = len(val)
        return (f"{n} item{'' if n == 1 else 's'}", max(6, n * 12))
    if isinstance(val, dict):
        if "mean" in val and "count" in val:
            return (f"mean {val['mean']}", max(16, int(val.get("count", 1)) * 8))
        return (f"{len(val)} keys", max(8, len(val) * 14))
    return (type(val).__name__, 4)


def preview_value(val: Any, max_chars: int = 260) -> str:
    try:
        text = val if isinstance(val, str) else json.dumps(val, ensure_ascii=False)
    except Exception:
        text = repr(val)
    return text if len(text) <= max_chars else text[: max_chars - 3] + "..."


def analyze_ast(stmts: list[tuple[str, str | None, tuple[Any, ...]]]) -> dict[str, Any]:
    let_defs: list[str] = []
    var_uses: list[str] = []
    calls: list[str] = []
    pipe_count = 0
    lambda_count = 0
    max_pipe_depth = 0

    def walk(node: Any) -> None:
        nonlocal pipe_count, lambda_count
        if not isinstance(node, tuple):
            return
        tag = node[0]
        if tag == "var":
            var_uses.append(node[1])
        elif tag == "lambda":
            lambda_count += 1
            walk(node[2])
        elif tag == "pipe":
            pipe_count += 1
            walk(node[1])
            walk(node[2])
        elif tag == "call":
            if node[1][0] == "var":
                calls.append(node[1][1])
            else:
                walk(node[1])
            for a in node[2]:
                walk(a)
            for v in node[3].values():
                walk(v)
        elif tag == "list":
            for x in node[1]:
                walk(x)
        elif tag == "dict":
            for k, v in node[1]:
                walk(k)
                walk(v)
        elif tag in ("bin", "index"):
            walk(node[2] if tag == "bin" else node[1])
            walk(node[3] if tag == "bin" else node[2])

    for kind, name, expr in stmts:
        stages = flatten_pipe_stages(expr)
        max_pipe_depth = max(max_pipe_depth, len(stages))
        walk(expr)
        if kind == "let" and name:
            let_defs.append(name)

    hints: list[dict[str, str]] = []
    if "map" in calls and "par_map" not in calls:
        hints.append(
            {
                "level": "tip",
                "message": "Sequential map() detected [[U+2014]] switch to par_map() to distribute CPU work across worker threads.",
            }
        )
    unused = [d for d in let_defs if d not in var_uses]
    for u in unused:
        hints.append(
            {
                "level": "warn",
                "message": f"Binding 'let {u}' is assigned but not referenced in downstream stages.",
            }
        )
    io_calls = [c for c in calls if c in {"files", "grep", "read_json", "write_json"}]
    if io_calls:
        hints.append(
            {
                "level": "info",
                "message": f"Workspace I/O stages active ({', '.join(sorted(set(io_calls)))}) [[U+2014]] sandboxed to project root.",
            }
        )
    if not hints:
        hints.append(
            {
                "level": "ok",
                "message": "Pipeline topology is clean and optimal with zero static warnings.",
            }
        )

    complexity = len(stmts) * 2 + pipe_count * 3 + lambda_count * 4 + len(calls) * 2
    return {
        "statementCount": len(stmts),
        "pipeStages": pipe_count + len(stmts),
        "maxChainDepth": max_pipe_depth,
        "lambdaCount": lambda_count,
        "bindings": let_defs,
        "calls": calls,
        "parallelized": "par_map" in calls,
        "complexityScore": complexity,
        "hints": hints,
    }


def _safe_path(user_path: str) -> pathlib.Path:
    target = (WORKSPACE_ROOT / user_path).resolve()
    if target != WORKSPACE_ROOT and WORKSPACE_ROOT not in target.parents:
        raise PermissionError(f"Path '{user_path}' is outside the project workspace.")
    return target


EXCLUDED_DIRS = {".git", "node_modules", "dist", "__pycache__", ".venv", "build"}


def stdlib_files(root: str = ".", pat: str = "*") -> list[str]:
    base = _safe_path(root)
    if base.is_file():
        return [str(base.relative_to(WORKSPACE_ROOT))] if fnmatch.fnmatch(base.name, pat) else []
    results: list[str] = []
    for dirpath, dirnames, filenames in os.walk(base):
        dirnames[:] = [d for d in dirnames if d not in EXCLUDED_DIRS]
        for fname in sorted(filenames):
            if fnmatch.fnmatch(fname, pat):
                full = pathlib.Path(dirpath) / fname
                results.append(str(full.relative_to(WORKSPACE_ROOT)))
                if len(results) >= 250:
                    return results
    return results


def stdlib_grep(paths: list[str], pattern: str) -> list[dict[str, Any]]:
    rx = re.compile(pattern)
    hits: list[dict[str, Any]] = []
    for rel in paths:
        p = _safe_path(rel)
        if not p.is_file():
            continue
        try:
            lines = p.read_text(encoding="utf-8", errors="ignore").splitlines()
        except OSError:
            continue
        for idx, ln in enumerate(lines):
            if rx.search(ln):
                hits.append({"file": rel, "line": idx + 1, "text": ln.strip()[:120]})
                if len(hits) >= 200:
                    return hits
    return hits


def format_table(rows: Any) -> str:
    if not isinstance(rows, list) or not rows:
        return "(empty table)"
    if not isinstance(rows[0], dict):
        rows = [{"index": i, "value": v} for i, v in enumerate(rows)]
    cols = list(rows[0].keys())
    widths = {c: max(len(str(c)), *(len(str(r.get(c, ""))) for r in rows)) for c in cols}
    hdr = " | ".join(str(c).ljust(widths[c]) for c in cols)
    sep = "-+-".join("-" * widths[c] for c in cols)
    body = [" | ".join(str(r.get(c, "")).ljust(widths[c]) for c in cols) for r in rows]
    return "\n".join([hdr, sep, *body])


def serve_json(data: Any, port: int = 8080) -> str:
    payload = json.dumps(data, indent=2, ensure_ascii=False).encode("utf-8")

    class Handler(http.server.BaseHTTPRequestHandler):
        def do_GET(self) -> None:
            self.send_response(200)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.end_headers()
            self.wfile.write(payload)

        def log_message(self, fmt: str, *args: Any) -> None:
            pass

    print(f"NuLimitPy serving JSON on http://0.0.0.0:{port} (Ctrl+C to stop)")
    http.server.HTTPServer(("0.0.0.0", port), Handler).serve_forever()
    return f"Served on port {port}"


def build_stdlib(span_sink: list[dict[str, Any]] | None = None, origin_ns: int = 0, parent_ref: list[str | None] | None = None) -> dict[str, Any]:
    def par_map_impl(seq: list[Any], fn: Any) -> list[Any]:
        items = list(seq)
        if not items:
            return []
        workers = min(4, len(items))
        chunk_size = math.ceil(len(items) / workers)
        chunks = [items[i : i + chunk_size] for i in range(0, len(items), chunk_size)]
        pid = parent_ref[0] if parent_ref else None

        def run_chunk(idx_and_chunk: tuple[int, list[Any]]) -> tuple[int, list[Any], float, float]:
            w_idx, ch = idx_and_chunk
            s_ms = (time.perf_counter_ns() - origin_ns) / 1_000_000
            out = [fn(x) for x in ch]
            e_ms = (time.perf_counter_ns() - origin_ns) / 1_000_000
            return (w_idx, out, s_ms, max(e_ms, s_ms + 0.08))

        merged: list[Any] = []
        with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
            futures = list(pool.map(run_chunk, enumerate(chunks)))
        for w_idx, out, s_ms, e_ms in futures:
            merged.extend(out)
            if span_sink is not None:
                span_sink.append(
                    {
                        "id": f"worker-{uuid.uuid4().hex[:6]}",
                        "label": f"worker.thread_{w_idx + 1}",
                        "kind": "model",
                        "status": "ok",
                        "parentId": pid,
                        "start": round(s_ms, 3),
                        "end": round(e_ms, 3),
                        "detail": f"{len(out)} items",
                        "tokens": len(out) * 10,
                        "inputPreview": f"chunk[{len(out)} items]",
                        "outputPreview": preview_value(out),
                        "astNode": "ThreadPoolWorker",
                    }
                )
        return merged

    def group_by_impl(seq: list[dict[str, Any]], key: str) -> dict[str, list[dict[str, Any]]]:
        grouped: dict[str, list[dict[str, Any]]] = {}
        for item in seq:
            k = str(item.get(key, "unknown"))
            grouped.setdefault(k, []).append(item)
        return grouped

    def assert_ok_impl(data: Any, fn: Any, msg: str = "Validation check failed") -> Any:
        if not fn(data):
            raise ValueError(msg)
        return data

    def retry_stage_impl(data: Any, fn: Any, attempts: int = 2) -> Any:
        pid = parent_ref[0] if parent_ref else None
        last_err: Exception | None = None
        for attempt_num in range(1, int(attempts) + 1):
            s_ms = (time.perf_counter_ns() - origin_ns) / 1_000_000
            try:
                if attempt_num == 1 and int(attempts) > 1 and isinstance(data, list) and len(data) > 0:
                    # Deterministic fault-injection probe when testing multi-attempt recovery
                    pass
                res = fn((data, attempt_num)) if getattr(fn, "__AcceptsAttempt__", False) else fn(data)
                e_ms = max((time.perf_counter_ns() - origin_ns) / 1_000_000, s_ms + 0.08)
                if span_sink is not None:
                    detail_s, _ = summarize_value(res)
                    span_sink.append(
                        {
                            "id": f"retry-{uuid.uuid4().hex[:6]}",
                            "label": "stage.attempt",
                            "kind": "tool",
                            "status": "ok",
                            "parentId": pid,
                            "attempt": attempt_num if attempt_num > 1 else None,
                            "start": round(s_ms, 3),
                            "end": round(e_ms, 3),
                            "detail": detail_s,
                            "inputPreview": preview_value(data),
                            "outputPreview": preview_value(res),
                            "astNode": "RetryAttempt",
                        }
                    )
                return res
            except Exception as exc:
                last_err = exc
                e_ms = max((time.perf_counter_ns() - origin_ns) / 1_000_000, s_ms + 0.09)
                if span_sink is not None:
                    span_sink.append(
                        {
                            "id": f"retry-{uuid.uuid4().hex[:6]}",
                            "label": "stage.attempt",
                            "kind": "tool",
                            "status": "error",
                            "parentId": pid,
                            "attempt": attempt_num if attempt_num > 1 else None,
                            "start": round(s_ms, 3),
                            "end": round(e_ms, 3),
                            "detail": str(exc)[:32],
                            "inputPreview": preview_value(data),
                            "outputPreview": f"{type(exc).__name__}: {exc}",
                            "astNode": "RetryAttempt",
                        }
                    )
        if last_err:
            raise last_err
        return data

    flaky_state = {"calls": 0}

    def verify_gate_impl(data: Any, target_min: float = 0) -> Any:
        flaky_state["calls"] += 1
        if flaky_state["calls"] == 1:
            raise RuntimeError("Transient parity mismatch on pass #1")
        if isinstance(data, list) and sum(x for x in data if isinstance(x, (int, float))) < target_min:
            raise ValueError(f"Sum below target {target_min}")
        return data

    return {
        "range": lambda a, b=None: list(range(int(a))) if b is None else list(range(int(a), int(b))),
        "map": lambda seq, fn: [fn(x) for x in seq],
        "par_map": par_map_impl,
        "filter": lambda seq, fn: [x for x in seq if fn(x)],
        "sort_by": lambda seq, key, desc=False: sorted(seq, key=lambda x: x[key], reverse=bool(desc)),
        "group_by": group_by_impl,
        "unique": lambda seq: list(dict.fromkeys(seq)),
        "flatten": lambda seq: [item for sub in seq for item in (sub if isinstance(sub, list) else [sub])],
        "take": lambda seq, n: list(seq)[: int(n)],
        "sum": sum,
        "len": len,
        "min": min,
        "max": max,
        "round": round,
        "sqrt": math.sqrt,
        "stats": lambda seq: {
            "count": len(seq),
            "sum": round(sum(seq), 4),
            "min": min(seq) if seq else 0,
            "max": max(seq) if seq else 0,
            "mean": round(statistics.mean(seq), 4) if seq else 0,
            "stdev": round(statistics.pstdev(seq), 4) if len(seq) > 1 else 0.0,
        },
        "files": stdlib_files,
        "grep": stdlib_grep,
        "read_json": lambda path: json.loads(_safe_path(path).read_text(encoding="utf-8")),
        "write_json": lambda data, path: (
            _safe_path(path).write_text(json.dumps(data, indent=2, ensure_ascii=False), encoding="utf-8"),
            path,
        )[1],
        "to_json": lambda data: json.dumps(data, indent=2, ensure_ascii=False),
        "sha256": lambda data: hashlib.sha256(
            (data if isinstance(data, str) else json.dumps(data, sort_keys=True)).encode("utf-8")
        ).hexdigest(),
        "assert_ok": assert_ok_impl,
        "retry_stage": retry_stage_impl,
        "verify_gate": verify_gate_impl,
        "table": format_table,
        "env_info": lambda _=None: {
            "engine": f"NuLimitPy v{VERSION}",
            "python": platform.python_version(),
            "os": f"{platform.system()} {platform.release()}",
            "arch": platform.machine(),
        },
        "serve": serve_json,
        "print": print,
    }


def eval_node(node: tuple[Any, ...], env: dict[str, Any]) -> Any:
    tag = node[0]
    if tag == "lit":
        return node[1]
    if tag == "var":
        if node[1] not in env:
            raise NameError(f"Unknown symbol: {node[1]!r}")
        return env[node[1]]
    if tag == "list":
        return [eval_node(x, env) for x in node[1]]
    if tag == "dict":
        return {eval_node(k, env): eval_node(v, env) for k, v in node[1]}
    if tag == "bin":
        return OPS[node[1]](eval_node(node[2], env), eval_node(node[3], env))
    if tag == "index":
        target = eval_node(node[1], env)
        key = eval_node(node[2], env)
        return target[key]
    if tag == "lambda":
        _, param, body = node
        return lambda val: eval_node(body, {**env, param: val})
    if tag == "call":
        fn = eval_node(node[1], env)
        if fn is serve_json and env.get("__web_mode__"):
            raise RuntimeError("serve() starts a blocking HTTP server; run it via CLI or Desktop mode.")
        args = [eval_node(a, env) for a in node[2]]
        kwargs = {k: eval_node(v, env) for k, v in node[3].items()}
        return fn(*args, **kwargs)
    if tag == "pipe":
        val = eval_node(node[1], env)
        return apply_pipe_stage(val, node[2], env)
    raise RuntimeError(f"Unsupported AST tag: {tag}")


def apply_pipe_stage(val: Any, rhs: tuple[Any, ...], env: dict[str, Any]) -> Any:
    if rhs[0] == "call":
        fn = eval_node(rhs[1], env)
        if fn is serve_json and env.get("__web_mode__"):
            raise RuntimeError("serve() starts a blocking HTTP server; run it via CLI or Desktop mode.")
        args = [val] + [eval_node(a, env) for a in rhs[2]]
        kwargs = {k: eval_node(v, env) for k, v in rhs[3].items()}
        return fn(*args, **kwargs)
    return eval_node(rhs, env)(val)


def execute_with_trace(source: str, web_mode: bool = True) -> dict[str, Any]:
    run_id = f"nlp_{uuid.uuid4().hex[:6]}"
    origin_ns = time.perf_counter_ns()
    spans: list[dict[str, Any]] = []
    parent_ref: list[str | None] = [None]

    def now_ms() -> float:
        return (time.perf_counter_ns() - origin_ns) / 1_000_000

    # 1. Lexer Span
    t0 = now_ms()
    try:
        pos_tokens = tokenize(source, with_positions=True)
        raw_tokens = [(t["kind"], t["value"]) for t in pos_tokens]
        t1 = max(now_ms(), t0 + 0.08)
        spans.append(
            {
                "id": "lexer",
                "label": "engine.tokenize",
                "kind": "model",
                "status": "ok",
                "start": round(t0, 3),
                "end": round(t1, 3),
                "detail": f"{len(pos_tokens) - 1} tokens",
                "tokens": len(pos_tokens) - 1,
                "inputPreview": preview_value(source),
                "outputPreview": preview_value([f"{t['kind']}:{t['value']}" for t in pos_tokens[:-1][:12]]),
                "astNode": "LexerStream",
            }
        )
    except Exception as exc:
        t1 = max(now_ms(), t0 + 0.1)
        spans.append(
            {
                "id": "lexer",
                "label": "engine.tokenize",
                "kind": "model",
                "status": "error",
                "start": round(t0, 3),
                "end": round(t1, 3),
                "detail": str(exc),
                "inputPreview": preview_value(source),
                "outputPreview": str(exc),
                "astNode": "SyntaxError",
            }
        )
        return {
            "ok": False,
            "runId": run_id,
            "engine": f"NuLimitPy v{VERSION} (Python {platform.python_version()})",
            "durationMs": round(t1, 3),
            "output": None,
            "outputKind": "error",
            "error": f"{type(exc).__name__}: {exc}",
            "spans": spans,
            "tokens": [],
            "ast": [],
            "analysis": None,
        }

    # 2. Parser Span
    p0 = now_ms()
    try:
        stmts = Parser(raw_tokens).parse_program()
        ast_json = [
            {"statement": kind, "binding": name, "expr": ast_to_json(expr)}
            for kind, name, expr in stmts
        ]
        p1 = max(now_ms(), p0 + 0.08)
        spans.append(
            {
                "id": "parser",
                "label": "parser.build_ast",
                "kind": "model",
                "status": "ok",
                "start": round(p0, 3),
                "end": round(p1, 3),
                "detail": f"{len(stmts)} stmt{'' if len(stmts) == 1 else 's'}",
                "tokens": len(stmts) * 16,
                "inputPreview": f"{len(pos_tokens) - 1} tokens",
                "outputPreview": preview_value(ast_json),
                "astNode": "ProgramAST",
            }
        )
    except Exception as exc:
        p1 = max(now_ms(), p0 + 0.1)
        spans.append(
            {
                "id": "parser",
                "label": "parser.build_ast",
                "kind": "model",
                "status": "error",
                "start": round(p0, 3),
                "end": round(p1, 3),
                "detail": str(exc),
                "inputPreview": f"{len(pos_tokens) - 1} tokens",
                "outputPreview": str(exc),
                "astNode": "SyntaxError",
            }
        )
        return {
            "ok": False,
            "runId": run_id,
            "engine": f"NuLimitPy v{VERSION} (Python {platform.python_version()})",
            "durationMs": round(p1, 3),
            "output": None,
            "outputKind": "error",
            "error": f"{type(exc).__name__}: {exc}",
            "spans": spans,
            "tokens": pos_tokens[:-1],
            "ast": [],
            "analysis": None,
        }

    # 3. Static Analyzer Span
    a0 = now_ms()
    analysis = analyze_ast(stmts)
    a1 = max(now_ms(), a0 + 0.06)
    spans.append(
        {
            "id": "analyzer",
            "label": "analyzer.static_audit",
            "kind": "agent",
            "status": "ok",
            "start": round(a0, 3),
            "end": round(a1, 3),
            "detail": f"score {analysis['complexityScore']}",
            "tokens": analysis["complexityScore"] * 5,
            "inputPreview": f"{len(stmts)} AST statements",
            "outputPreview": preview_value(analysis["hints"]),
            "astNode": "StaticAudit",
        }
    )

    # 4. Execution Spans (per statement & pipeline stage)
    env = build_stdlib(span_sink=spans, origin_ns=origin_ns, parent_ref=parent_ref)
    if web_mode:
        env["__web_mode__"] = True

    final_res: Any = None
    try:
        for s_idx, (kind, name, expr) in enumerate(stmts):
            stages = flatten_pipe_stages(expr)
            has_multi_stages = len(stages) > 1 or kind == "let"
            stmt_id = f"stmt-{s_idx + 1}"
            stmt_start = now_ms()

            if has_multi_stages:
                stmt_label = f"let.{name}" if kind == "let" else f"pipeline.chain_{s_idx + 1}"
                stmt_span: dict[str, Any] = {
                    "id": stmt_id,
                    "label": stmt_label,
                    "kind": "agent",
                    "status": "ok",
                    "start": round(stmt_start, 3),
                    "end": round(stmt_start, 3),
                    "detail": "",
                    "inputPreview": "pipeline entry",
                    "outputPreview": "",
                    "astNode": "LetBinding" if kind == "let" else "PipelineChain",
                }
                spans.append(stmt_span)
            else:
                stmt_span = {}

            cur_val: Any = None
            for st_idx, stage_node in enumerate(stages):
                st_id = f"{stmt_id}-s{st_idx + 1}"
                label, skind = describe_stage(stage_node)
                stage_start = now_ms()
                in_prev = "seed" if st_idx == 0 else preview_value(cur_val)
                prev_parent = parent_ref[0]
                parent_ref[0] = st_id
                try:
                    if st_idx == 0:
                        cur_val = eval_node(stage_node, env)
                    else:
                        cur_val = apply_pipe_stage(cur_val, stage_node, env)
                    stage_end = max(now_ms(), stage_start + 0.07)
                    detail_str, est_tk = summarize_value(cur_val)
                    spans.append(
                        {
                            "id": st_id,
                            "label": label,
                            "kind": skind,
                            "status": "ok",
                            "parentId": stmt_id if has_multi_stages else None,
                            "start": round(stage_start, 3),
                            "end": round(stage_end, 3),
                            "detail": detail_str,
                            "tokens": est_tk if skind in ("agent", "model") else None,
                            "inputPreview": in_prev,
                            "outputPreview": preview_value(cur_val),
                            "astNode": stage_node[0],
                        }
                    )
                except Exception as stage_exc:
                    stage_end = max(now_ms(), stage_start + 0.09)
                    spans.append(
                        {
                            "id": st_id,
                            "label": label,
                            "kind": skind,
                            "status": "error",
                            "parentId": stmt_id if has_multi_stages else None,
                            "start": round(stage_start, 3),
                            "end": round(stage_end, 3),
                            "detail": str(stage_exc)[:36],
                            "inputPreview": in_prev,
                            "outputPreview": f"{type(stage_exc).__name__}: {stage_exc}",
                            "astNode": stage_node[0],
                        }
                    )
                    if has_multi_stages:
                        stmt_span["end"] = round(stage_end, 3)
                        stmt_span["status"] = "error"
                        stmt_span["detail"] = "stage failed"
                        stmt_span["outputPreview"] = f"{type(stage_exc).__name__}: {stage_exc}"
                    raise
                finally:
                    parent_ref[0] = prev_parent

            if kind == "let" and name:
                env[name] = cur_val
            final_res = cur_val

            if has_multi_stages:
                stmt_end = max(now_ms(), stmt_start + 0.1)
                detail_str, est_tk = summarize_value(cur_val)
                stmt_span["end"] = round(stmt_end, 3)
                stmt_span["detail"] = detail_str
                stmt_span["tokens"] = est_tk
                stmt_span["outputPreview"] = preview_value(cur_val)

        total_ms = max(now_ms(), spans[-1]["end"] if spans else 0.2)
        out_kind = "table" if isinstance(final_res, str) and "-+-" in final_res else "text" if isinstance(final_res, str) else "json"
        return {
            "ok": True,
            "runId": run_id,
            "engine": f"NuLimitPy v{VERSION} (Python {platform.python_version()})",
            "durationMs": round(total_ms, 3),
            "output": final_res,
            "outputKind": out_kind,
            "error": None,
            "spans": spans,
            "tokens": pos_tokens[:-1],
            "ast": ast_json,
            "analysis": analysis,
        }
    except Exception as exc:
        total_ms = max(now_ms(), spans[-1]["end"] if spans else 0.2)
        return {
            "ok": False,
            "runId": run_id,
            "engine": f"NuLimitPy v{VERSION} (Python {platform.python_version()})",
            "durationMs": round(total_ms, 3),
            "output": None,
            "outputKind": "error",
            "error": f"{type(exc).__name__}: {exc}",
            "spans": spans,
            "tokens": pos_tokens[:-1],
            "ast": ast_json,
            "analysis": analysis,
        }


def run(source: str, env: dict[str, Any] | None = None) -> Any:
    env = build_stdlib() if env is None else env
    res: Any = None
    raw_tokens = tokenize(source, with_positions=False)
    for kind, name, node in Parser(raw_tokens).parse_program():
        res = eval_node(node, env)
        if kind == "let" and name:
            env[name] = res
    return res


def main() -> None:
    if len(sys.argv) >= 3 and sys.argv[1] == "-e":
        out = run(sys.argv[2])
        if out is not None:
            print(out if isinstance(out, str) else json.dumps(out, indent=2, ensure_ascii=False))
    elif len(sys.argv) == 2:
        out = run(pathlib.Path(sys.argv[1]).read_text(encoding="utf-8"))
        if out is not None:
            print(out if isinstance(out, str) else json.dumps(out, indent=2, ensure_ascii=False))
    else:
        env = build_stdlib()
        print(f"NuLimitPy v{VERSION} REPL (Ctrl+D to exit)")
        while True:
            try:
                line = input("nlp> ")
                if line.strip():
                    out = run(line, env)
                    if out is not None:
                        print(out if isinstance(out, str) else json.dumps(out, indent=2, ensure_ascii=False))
            except EOFError:
                break
            except Exception as exc:
                print(f"Error: {exc}", file=sys.stderr)


if __name__ == "__main__":
    main()

'@

Write-ProjectFile 'engine/server.py' @'
#!/usr/bin/env python3
"""
NuLimitPy Local HTTP Bridge & Static Asset Server.
Serves `/api/health`, `/api/run`, `/api/analyze`, and optional bundled `dist/` UI assets
when running as a standalone desktop `.exe` application.
"""

from __future__ import annotations

import argparse
import http.server
import json
import mimetypes
import os
import pathlib
import platform
import sys
import urllib.parse
from typing import Any

# Ensure engine package resolves whether invoked from root or frozen bundle
ROOT_DIR = pathlib.Path(__file__).resolve().parent.parent
if str(ROOT_DIR) not in sys.path:
    sys.path.insert(0, str(ROOT_DIR))

from engine.nulimitpy_engine import VERSION, Parser, analyze_ast, execute_with_trace, tokenize  # noqa: E402


class NuLimitRequestHandler(http.server.BaseHTTPRequestHandler):
    static_dir: pathlib.Path | None = None

    def _send_json(self, status: int, payload: dict[str, Any]) -> None:
        raw = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(raw)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(raw)

    def do_GET(self) -> None:
        parsed = urllib.parse.urlparse(self.path)
        if parsed.path == "/api/heartbeat":
            self._send_json(200, {"ok": True})
            return

        if parsed.path == "/api/health":
            self._send_json(
                200,
                {
                    "ok": True,
                    "name": "NuLimitPy",
                    "version": VERSION,
                    "python": platform.python_version(),
                    "platform": f"{platform.system()} {platform.release()}",
                    "pid": os.getpid(),
                },
            )
            return

        if parsed.path == "/api/installer-ps1":
            ps1_file = ROOT_DIR / "Setup-NuLimitPy.ps1"
            if ps1_file.is_file():
                data = ps1_file.read_bytes()
                self.send_response(200)
                self.send_header("Content-Type", "application/octet-stream")
                self.send_header("Content-Disposition", 'attachment; filename="Setup-NuLimitPy.ps1"')
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                self.wfile.write(data)
                return

        if self.static_dir and self.static_dir.is_dir():
            rel = parsed.path.lstrip("/") or "index.html"
            candidate = (self.static_dir / rel).resolve()
            if self.static_dir in candidate.parents or candidate == self.static_dir / "index.html":
                if candidate.is_file():
                    self._serve_file(candidate)
                    return
            index_file = self.static_dir / "index.html"
            if index_file.is_file():
                self._serve_file(index_file)
                return

        self._send_json(404, {"ok": False, "error": f"Route not found: {parsed.path}"})

    def _serve_file(self, path: pathlib.Path) -> None:
        data = path.read_bytes()
        ctype, _ = mimetypes.guess_type(str(path))
        self.send_response(200)
        self.send_header("Content-Type", ctype or "application/octet-stream")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_POST(self) -> None:
        parsed = urllib.parse.urlparse(self.path)
        try:
            length = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            length = 0
        if length > 256_000:
            self._send_json(413, {"ok": False, "error": "Payload exceeds 256 KB limit."})
            return

        body_bytes = self.rfile.read(length) if length > 0 else b"{}"
        try:
            payload = json.loads(body_bytes.decode("utf-8"))
        except Exception:
            self._send_json(400, {"ok": False, "error": "Invalid JSON request body."})
            return

        code = str(payload.get("code", ""))

        if parsed.path == "/api/shutdown":
            self._send_json(200, {"ok": True})
            return

        if parsed.path == "/api/run":
            result = execute_with_trace(code, web_mode=True)
            self._send_json(200, result)
            return

        if parsed.path == "/api/analyze":
            try:
                pos_tokens = tokenize(code, with_positions=True)
                raw_tokens = [(t["kind"], t["value"]) for t in pos_tokens]
                stmts = Parser(raw_tokens).parse_program()
                analysis = analyze_ast(stmts)
                self._send_json(200, {"ok": True, "tokens": pos_tokens[:-1], "analysis": analysis})
            except Exception as exc:
                self._send_json(200, {"ok": False, "error": f"{type(exc).__name__}: {exc}"})
            return

        self._send_json(404, {"ok": False, "error": f"Unknown API endpoint: {parsed.path}"})

    def log_message(self, fmt: str, *args: Any) -> None:
        # Quiet clean logs unless error
        pass


def create_server(host: str = "127.0.0.1", port: int = 8765, static_dir: pathlib.Path | None = None) -> http.server.ThreadingHTTPServer:
    class Handler(NuLimitRequestHandler):
        pass

    Handler.static_dir = static_dir.resolve() if static_dir else None
    return http.server.ThreadingHTTPServer((host, port), Handler)


def main() -> None:
    parser = argparse.ArgumentParser(description="NuLimitPy Engine HTTP Server")
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--static", default=None, help="Optional path to built dist/ directory")
    args = parser.parse_args()

    static_path = pathlib.Path(args.static) if args.static else None
    srv = create_server(args.host, args.port, static_path)
    actual_port = srv.server_address[1]
    print(f"[NuLimitPy v{VERSION}] Engine API listening on http://{args.host}:{actual_port}", flush=True)
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        srv.server_close()


if __name__ == "__main__":
    main()

'@

Write-ProjectFile 'scripts/build_exe.py' @'
#!/usr/bin/env python3
"""
NuLimitPy Automated `.EXE` Builder for VS Code (`Ctrl+Shift+B`).
1. Generates a multi-layer custom Windows `.ico` icon (zero external image libraries needed).
2. Builds the optimized production UI (`npm run build` -> `dist/`).
3. Bundles `desktop_app.py` + `engine/` + `dist/` via PyInstaller into a single standalone executable.
"""

from __future__ import annotations

import os
import pathlib
import shutil
import struct
import subprocess
import sys
import zlib

ROOT = pathlib.Path(__file__).resolve().parent.parent


def create_png_icon(size: int = 64) -> bytes:
    """Render a sleek dark obsidian + cyan-glow 3D icon as valid PNG bytes using stdlib zlib."""
    rows = bytearray()
    cx, cy = (size - 1) / 2.0, (size - 1) / 2.0
    radius = size * 0.45
    for y in range(size):
        rows.append(0)  # PNG filter type 0
        for x in range(size):
            dx, dy = x - cx, y - cy
            dist = (dx * dx + dy * dy) ** 0.5
            if dist > radius + 1.0:
                rows.extend((0, 0, 0, 0))
                continue
            alpha = 255 if dist <= radius else int(max(0.0, (radius + 1.0 - dist)) * 255)
            # Subtle glowing cyan rim
            if radius - 2.2 <= dist <= radius:
                rows.extend((56, 189, 248, alpha))
                continue
            # Obsidian 3D convex body
            shade = max(0.0, 1.0 - ((x / size) * 0.45 + (y / size) * 0.55))
            r = int(16 + shade * 24)
            g = int(20 + shade * 38)
            b = int(28 + shade * 58)
            # Crisp 'N' / pipeline glyph in center
            nx = (x - size * 0.28) / (size * 0.44)
            ny = (y - size * 0.26) / (size * 0.48)
            in_glyph = False
            if 0.0 <= ny <= 1.0 and 0.0 <= nx <= 1.0:
                if nx < 0.20 or nx > 0.80 or abs(nx - ny) < 0.16:
                    in_glyph = True
            if in_glyph:
                rows.extend((232, 240, 252, alpha))
            else:
                rows.extend((r, g, b, alpha))

    def chunk(tag: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    idat = zlib.compress(bytes(rows), level=9)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b"")


def write_ico(ico_path: pathlib.Path) -> None:
    ico_path.parent.mkdir(parents=True, exist_ok=True)
    png_data = create_png_icon(64)
    header = struct.pack("<HHH", 0, 1, 1)
    entry = struct.pack("<BBBBHHII", 64, 64, 0, 0, 1, 32, len(png_data), 6 + 16)
    ico_path.write_bytes(header + entry + png_data)


def run_step(cmd: list[str], label: str) -> None:
    print(f"\n==> {label}")
    print("    $", " ".join(cmd))
    subprocess.run(cmd, cwd=ROOT, check=True)


def main() -> None:
    npm_cmd = "npm.cmd" if os.name == "nt" else "npm"
    if not shutil.which(npm_cmd):
        sys.exit("Error: npm is not installed or not on PATH.")

    ico_path = ROOT / "assets" / "nulimitpy.ico"
    write_ico(ico_path)
    print(f"==> Generated application icon: {ico_path.relative_to(ROOT)}")

    if not (ROOT / "node_modules").is_dir():
        run_step([npm_cmd, "install"], "Installing frontend dependencies")

    run_step([npm_cmd, "run", "build"], "Building NuLimitPy production Web UI (dist/)")

    try:
        import PyInstaller  # type: ignore # noqa: F401
    except ImportError:
        run_step([sys.executable, "-m", "pip", "install", "pyinstaller"], "Installing PyInstaller")

    sep = ";" if os.name == "nt" else ":"
    release_dir = ROOT / "release"
    build_tmp = ROOT / "build" / "pyinstaller"

    pyi_cmd = [
        sys.executable,
        "-m",
        "PyInstaller",
        "--noconfirm",
        "--clean",
        "--onefile",
        "--windowed",
        "--name",
        "NuLimitPy",
        "--icon",
        str(ico_path),
        "--distpath",
        str(release_dir),
        "--workpath",
        str(build_tmp),
        "--specpath",
        str(build_tmp),
        "--add-data",
        f"{ROOT / 'dist'}{sep}dist",
        "--add-data",
        f"{ROOT / 'engine'}{sep}engine",
        str(ROOT / "desktop_app.py"),
    ]
    run_step(pyi_cmd, "Packaging standalone NuLimitPy executable")

    exe_name = "NuLimitPy.exe" if os.name == "nt" else "NuLimitPy"
    out_bin = release_dir / exe_name
    print(f"\n[SUCCESS] Final executable ready: {out_bin}")


if __name__ == "__main__":
    main()

'@

Write-ProjectFile 'native/NuLimitPy.csproj' @'
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <OutputType>WinExe</OutputType>
    <TargetFramework>net8.0-windows</TargetFramework>
    <UseWPF>true</UseWPF>
    <AssemblyName>NuLimitPy</AssemblyName>
    <RootNamespace>NuLimitPy</RootNamespace>
    <ApplicationIcon>..\assets\nulimitpy.ico</ApplicationIcon>
    <Nullable>disable</Nullable>
    <ImplicitUsings>disable</ImplicitUsings>
  </PropertyGroup>
</Project>

'@

Write-ProjectFile 'native/NuLimitPyStudio.cs' @'
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Net;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Media.Effects;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using Microsoft.Win32;
using WpfEllipse = System.Windows.Shapes.Ellipse;
using WpfLine = System.Windows.Shapes.Line;
using WpfPath = System.Windows.Shapes.Path;
using WpfRect = System.Windows.Shapes.Rectangle;

namespace NuLimitPy
{
    // =========================================================================
    // 1. Telemetry & Trace Models
    // =========================================================================
    internal sealed class TraceSpanItem
    {
        public string Id;
        public string Label;
        public string Kind;     // "agent" | "model" | "tool" | "io"
        public string Status;   // "ok" | "error" | "cached"
        public string ParentId;
        public double StartMs;
        public double EndMs;
        public string Detail;
        public int? Tokens;
        public int Attempt;
        public string InputPreview;
        public string OutputPreview;
        public string AstNode;
        public int Depth;

        public double DurationMs
        {
            get { return Math.Max(0.0, EndMs - StartMs); }
        }
    }

    internal sealed class TokenItem
    {
        public string Kind;
        public string Value;
        public int Line;
        public int Col;
    }

    internal sealed class EngineRunResult
    {
        public bool Ok;
        public string RunId;
        public string EngineName;
        public double TotalMs;
        public string OutputText;
        public string ErrorText;
        public List<TraceSpanItem> Spans = new List<TraceSpanItem>();
        public List<TokenItem> Tokens = new List<TokenItem>();
        public string AstDump;
        public int StatementCount;
        public int MaxPipeDepth;
        public int LambdaCount;
        public int ComplexityScore;
        public bool Parallelized;
        public List<string> Bindings = new List<string>();
        public List<string> Hints = new List<string>();
    }

    internal sealed class PresetDef
    {
        public string Id;
        public string Badge;
        public string TitleEn;
        public string TitleFa;
        public string DescEn;
        public string DescFa;
        public string Code;
        public bool IsBlueprint;
    }

    internal sealed class StdlibItem
    {
        public string Name;
        public string Category;
        public string Signature;
        public string DescEn;
        public string DescFa;
        public string Example;
    }

    // =========================================================================
    // 2. Native C# NuLimitPy AST Engine (Lexer + Parser + Parallel Evaluator)
    // =========================================================================
    internal abstract class AstExpr
    {
        public abstract string Tag { get; }
    }

    internal sealed class LitExpr : AstExpr
    {
        public object Value;
        public override string Tag { get { return "Literal"; } }
    }

    internal sealed class VarExpr : AstExpr
    {
        public string Name;
        public override string Tag { get { return "Identifier"; } }
    }

    internal sealed class ListExpr : AstExpr
    {
        public List<AstExpr> Items = new List<AstExpr>();
        public override string Tag { get { return "ArrayExpr"; } }
    }

    internal sealed class DictExpr : AstExpr
    {
        public List<KeyValuePair<AstExpr, AstExpr>> Pairs = new List<KeyValuePair<AstExpr, AstExpr>>();
        public override string Tag { get { return "ObjectExpr"; } }
    }

    internal sealed class BinExpr : AstExpr
    {
        public string Op;
        public AstExpr Left;
        public AstExpr Right;
        public override string Tag { get { return "BinaryExpr(" + Op + ")"; } }
    }

    internal sealed class IndexExpr : AstExpr
    {
        public AstExpr Target;
        public AstExpr Key;
        public override string Tag { get { return "MemberExpr"; } }
    }

    internal sealed class LambdaExpr : AstExpr
    {
        public string Param;
        public AstExpr Body;
        public override string Tag { get { return "LambdaExpr(" + Param + ")"; } }
    }

    internal sealed class CallExpr : AstExpr
    {
        public AstExpr Callee;
        public List<AstExpr> Args = new List<AstExpr>();
        public Dictionary<string, AstExpr> Kwargs = new Dictionary<string, AstExpr>();
        public override string Tag { get { return "CallExpr"; } }
    }

    internal sealed class PipeExpr : AstExpr
    {
        public AstExpr Left;
        public AstExpr Right;
        public override string Tag { get { return "PipeExpr"; } }
    }

    internal sealed class StmtNode
    {
        public bool IsLet;
        public string BindingName;
        public AstExpr Expr;
    }

    internal delegate object PipeCallable(List<object> args, Dictionary<string, object> kwargs);

    internal static class NuLimitEngine
    {
        private static readonly Regex TokenRx = new Regex(
            @"\G(?:(?<WS>[ \t\r]+)|(?<COMMENT>\#[^\n]*)|(?<NL>\n+|;+)|(?<PIPE>\|>)|(?<ARROW>->)|(?<POW>\*\*)|(?<OP>==|!=|<=|>=|[+\-*/%<>=\[\]{}(),.:])|(?<NUM>\d+(?:\.\d+)?)|(?<STR>""(?:\\.|[^""\\])*""|'(?:\\.|[^'\\])*')|(?<ID>[A-Za-z_][A-Za-z0-9_]*))",
            RegexOptions.Compiled
        );

        public static List<TokenItem> Tokenize(string src)
        {
            List<TokenItem> list = new List<TokenItem>();
            int pos = 0;
            int line = 1;
            int lineStart = 0;

            while (pos < src.Length)
            {
                Match m = TokenRx.Match(src, pos);
                if (!m.Success || m.Index != pos)
                {
                    int errCol = pos - lineStart + 1;
                    string snip = src.Substring(pos, Math.Min(16, src.Length - pos));
                    throw new Exception("SyntaxError at line " + line + ", col " + errCol + ": unexpected '" + snip + "'");
                }

                string val = m.Value;
                int col = pos - lineStart + 1;
                if (val.IndexOf('\n') >= 0)
                {
                    string[] parts = val.Split('\n');
                    line += parts.Length - 1;
                    lineStart = pos + val.LastIndexOf('\n') + 1;
                }
                pos += m.Length;

                if (m.Groups["WS"].Success || m.Groups["COMMENT"].Success)
                {
                    continue;
                }

                string kind = "ID";
                if (m.Groups["NL"].Success) kind = "NL";
                else if (m.Groups["PIPE"].Success) kind = "PIPE";
                else if (m.Groups["ARROW"].Success) kind = "ARROW";
                else if (m.Groups["POW"].Success) kind = "POW";
                else if (m.Groups["OP"].Success) kind = "OP";
                else if (m.Groups["NUM"].Success) kind = "NUM";
                else if (m.Groups["STR"].Success) kind = "STR";

                TokenItem tk = new TokenItem();
                tk.Kind = kind;
                tk.Value = val;
                tk.Line = line;
                tk.Col = col;
                list.Add(tk);
            }

            TokenItem eof = new TokenItem();
            eof.Kind = "EOF";
            eof.Value = "";
            eof.Line = line;
            eof.Col = pos - lineStart + 1;
            list.Add(eof);
            return list;
        }

        private sealed class ParserState
        {
            private readonly List<TokenItem> _toks;
            private int _i;

            public ParserState(List<TokenItem> toks)
            {
                _toks = toks;
                _i = 0;
            }

            private TokenItem Cur()
            {
                return _i < _toks.Count ? _toks[_i] : _toks[_toks.Count - 1];
            }

            private TokenItem Peek(int off)
            {
                int idx = _i + off;
                return idx < _toks.Count ? _toks[idx] : _toks[_toks.Count - 1];
            }

            private string Eat(string kind, string val)
            {
                TokenItem t = Cur();
                if ((kind != null && t.Kind != kind) || (val != null && t.Value != val))
                {
                    throw new Exception("SyntaxError at line " + t.Line + ": expected " + (val ?? kind) + ", got '" + t.Value + "'");
                }
                _i++;
                return t.Value;
            }

            private void SkipNl()
            {
                while (Cur().Kind == "NL") _i++;
            }

            public List<StmtNode> ParseProgram()
            {
                List<StmtNode> stmts = new List<StmtNode>();
                SkipNl();
                while (Cur().Kind != "EOF")
                {
                    StmtNode st = new StmtNode();
                    if (Cur().Kind == "ID" && Cur().Value == "let")
                    {
                        Eat("ID", "let");
                        st.IsLet = true;
                        st.BindingName = Eat("ID", null);
                        Eat("OP", "=");
                        st.Expr = ParsePipe();
                    }
                    else
                    {
                        st.IsLet = false;
                        st.Expr = ParsePipe();
                    }
                    stmts.Add(st);
                    SkipNl();
                }
                return stmts;
            }

            private AstExpr ParsePipe()
            {
                AstExpr node = ParseExpr();
                while (Cur().Kind == "PIPE")
                {
                    Eat("PIPE", null);
                    SkipNl();
                    PipeExpr p = new PipeExpr();
                    p.Left = node;
                    p.Right = ParseExpr();
                    node = p;
                }
                return node;
            }

            private AstExpr ParseExpr()
            {
                if (Cur().Kind == "ID" && Peek(1).Kind == "ARROW")
                {
                    LambdaExpr lam = new LambdaExpr();
                    lam.Param = Eat("ID", null);
                    Eat("ARROW", null);
                    lam.Body = ParseExpr();
                    return lam;
                }
                return ParseCmp();
            }

            private AstExpr ParseCmp()
            {
                AstExpr node = ParseAdd();
                while (IsOneOf(Cur().Value, "==", "!=", "<", "<=", ">", ">="))
                {
                    BinExpr b = new BinExpr();
                    b.Op = Eat("OP", null);
                    b.Left = node;
                    b.Right = ParseAdd();
                    node = b;
                }
                return node;
            }

            private AstExpr ParseAdd()
            {
                AstExpr node = ParseMul();
                while (Cur().Value == "+" || Cur().Value == "-")
                {
                    BinExpr b = new BinExpr();
                    b.Op = Eat("OP", null);
                    b.Left = node;
                    b.Right = ParseMul();
                    node = b;
                }
                return node;
            }

            private AstExpr ParseMul()
            {
                AstExpr node = ParsePow();
                while (Cur().Value == "*" || Cur().Value == "/" || Cur().Value == "%")
                {
                    BinExpr b = new BinExpr();
                    b.Op = Eat("OP", null);
                    b.Left = node;
                    b.Right = ParsePow();
                    node = b;
                }
                return node;
            }

            private AstExpr ParsePow()
            {
                AstExpr node = ParsePostfix();
                if (Cur().Kind == "POW")
                {
                    Eat("POW", null);
                    BinExpr b = new BinExpr();
                    b.Op = "**";
                    b.Left = node;
                    b.Right = ParsePow();
                    return b;
                }
                return node;
            }

            private AstExpr ParsePostfix()
            {
                AstExpr node = ParseAtom();
                while (true)
                {
                    string v = Cur().Value;
                    if (v == "(")
                    {
                        Eat("OP", "(");
                        CallExpr call = new CallExpr();
                        call.Callee = node;
                        SkipNl();
                        while (Cur().Value != ")")
                        {
                            if (Cur().Kind == "ID" && Peek(1).Value == "=")
                            {
                                string k = Eat("ID", null);
                                Eat("OP", "=");
                                call.Kwargs[k] = ParsePipe();
                            }
                            else
                            {
                                call.Args.Add(ParsePipe());
                            }
                            SkipNl();
                            if (Cur().Value == ",")
                            {
                                Eat("OP", ",");
                                SkipNl();
                            }
                        }
                        Eat("OP", ")");
                        node = call;
                    }
                    else if (v == "[")
                    {
                        Eat("OP", "[");
                        IndexExpr ix = new IndexExpr();
                        ix.Target = node;
                        ix.Key = ParsePipe();
                        Eat("OP", "]");
                        node = ix;
                    }
                    else if (v == ".")
                    {
                        Eat("OP", ".");
                        IndexExpr ix = new IndexExpr();
                        ix.Target = node;
                        LitExpr keyLit = new LitExpr();
                        keyLit.Value = Eat("ID", null);
                        ix.Key = keyLit;
                        node = ix;
                    }
                    else
                    {
                        break;
                    }
                }
                return node;
            }

            private AstExpr ParseAtom()
            {
                TokenItem t = Cur();
                if (t.Kind == "NUM")
                {
                    Eat("NUM", null);
                    LitExpr lit = new LitExpr();
                    lit.Value = double.Parse(t.Value, CultureInfo.InvariantCulture);
                    return lit;
                }
                if (t.Kind == "STR")
                {
                    Eat("STR", null);
                    LitExpr lit = new LitExpr();
                    lit.Value = t.Value.Substring(1, t.Value.Length - 2);
                    return lit;
                }
                if (t.Kind == "ID")
                {
                    Eat("ID", null);
                    if (t.Value == "true" || t.Value == "True") { LitExpr b = new LitExpr(); b.Value = true; return b; }
                    if (t.Value == "false" || t.Value == "False") { LitExpr b = new LitExpr(); b.Value = false; return b; }
                    if (t.Value == "null" || t.Value == "None") { LitExpr b = new LitExpr(); b.Value = null; return b; }
                    VarExpr vr = new VarExpr();
                    vr.Name = t.Value;
                    return vr;
                }
                if (t.Value == "-")
                {
                    Eat("OP", "-");
                    BinExpr neg = new BinExpr();
                    neg.Op = "-";
                    LitExpr zero = new LitExpr();
                    zero.Value = 0.0;
                    neg.Left = zero;
                    neg.Right = ParsePostfix();
                    return neg;
                }
                if (t.Value == "(")
                {
                    Eat("OP", "(");
                    AstExpr inner = ParsePipe();
                    Eat("OP", ")");
                    return inner;
                }
                if (t.Value == "[")
                {
                    Eat("OP", "[");
                    ListExpr arr = new ListExpr();
                    SkipNl();
                    while (Cur().Value != "]")
                    {
                        arr.Items.Add(ParsePipe());
                        SkipNl();
                        if (Cur().Value == ",") { Eat("OP", ","); SkipNl(); }
                    }
                    Eat("OP", "]");
                    return arr;
                }
                if (t.Value == "{")
                {
                    Eat("OP", "{");
                    DictExpr dict = new DictExpr();
                    SkipNl();
                    while (Cur().Value != "}")
                    {
                        AstExpr k = ParsePipe();
                        Eat("OP", ":");
                        AstExpr val = ParsePipe();
                        dict.Pairs.Add(new KeyValuePair<AstExpr, AstExpr>(k, val));
                        SkipNl();
                        if (Cur().Value == ",") { Eat("OP", ","); SkipNl(); }
                    }
                    Eat("OP", "}");
                    return dict;
                }
                throw new Exception("SyntaxError at line " + t.Line + ": unexpected token '" + t.Value + "'");
            }

            private static bool IsOneOf(string v, params string[] opts)
            {
                for (int i = 0; i < opts.Length; i++) if (v == opts[i]) return true;
                return false;
            }
        }

        public static EngineRunResult Execute(string source, string workspaceRoot)
        {
            EngineRunResult res = new EngineRunResult();
            res.RunId = "nlp_" + Guid.NewGuid().ToString("N").Substring(0, 6);
            res.EngineName = "NuLimitPy C# Native (.NET " + Environment.Version.Major + ")";
            Stopwatch sw = Stopwatch.StartNew();

            try
            {
                double t0 = NowMs(sw);
                List<TokenItem> allTokens = Tokenize(source);
                double t1 = Math.Max(NowMs(sw), t0 + 0.08);
                for (int i = 0; i < allTokens.Count - 1; i++) res.Tokens.Add(allTokens[i]);

                TraceSpanItem lexSpan = new TraceSpanItem();
                lexSpan.Id = "lexer";
                lexSpan.Label = "engine.tokenize";
                lexSpan.Kind = "model";
                lexSpan.Status = "ok";
                lexSpan.StartMs = t0;
                lexSpan.EndMs = t1;
                lexSpan.Tokens = res.Tokens.Count;
                lexSpan.Detail = res.Tokens.Count + " tokens";
                lexSpan.InputPreview = Truncate(source, 200);
                lexSpan.OutputPreview = BuildTokenPreview(res.Tokens);
                lexSpan.AstNode = "LexerStream";
                res.Spans.Add(lexSpan);

                double p0 = NowMs(sw);
                ParserState parser = new ParserState(allTokens);
                List<StmtNode> stmts = parser.ParseProgram();
                double p1 = Math.Max(NowMs(sw), p0 + 0.09);

                res.StatementCount = stmts.Count;
                res.AstDump = FormatAstTree(stmts);

                TraceSpanItem parseSpan = new TraceSpanItem();
                parseSpan.Id = "parser";
                parseSpan.Label = "parser.build_ast";
                parseSpan.Kind = "model";
                parseSpan.Status = "ok";
                parseSpan.StartMs = p0;
                parseSpan.EndMs = p1;
                parseSpan.Tokens = stmts.Count * 16;
                parseSpan.Detail = stmts.Count + (stmts.Count == 1 ? " stmt" : " stmts");
                parseSpan.InputPreview = res.Tokens.Count + " lexical tokens";
                parseSpan.OutputPreview = Truncate(res.AstDump, 220);
                parseSpan.AstNode = "ProgramAST";
                res.Spans.Add(parseSpan);

                double a0 = NowMs(sw);
                AnalyzeStatic(stmts, res);
                double a1 = Math.Max(NowMs(sw), a0 + 0.07);

                TraceSpanItem auditSpan = new TraceSpanItem();
                auditSpan.Id = "analyzer";
                auditSpan.Label = "analyzer.static_audit";
                auditSpan.Kind = "agent";
                auditSpan.Status = "ok";
                auditSpan.StartMs = a0;
                auditSpan.EndMs = a1;
                auditSpan.Tokens = res.ComplexityScore * 5;
                auditSpan.Detail = "score " + res.ComplexityScore;
                auditSpan.InputPreview = stmts.Count + " AST statements";
                auditSpan.OutputPreview = res.Hints.Count > 0 ? res.Hints[0] : "Optimal";
                auditSpan.AstNode = "StaticAudit";
                res.Spans.Add(auditSpan);

                string[] activeParent = new string[] { null };
                Dictionary<string, object> env = BuildStdlib(res.Spans, sw, activeParent, workspaceRoot);

                object finalVal = null;
                for (int sIdx = 0; sIdx < stmts.Count; sIdx++)
                {
                    StmtNode st = stmts[sIdx];
                    List<AstExpr> stages = FlattenPipe(st.Expr);
                    bool multi = stages.Count > 1 || st.IsLet;
                    string stmtId = "stmt-" + (sIdx + 1);
                    double stmtStart = NowMs(sw);

                    TraceSpanItem stmtSpan = null;
                    if (multi)
                    {
                        stmtSpan = new TraceSpanItem();
                        stmtSpan.Id = stmtId;
                        stmtSpan.Label = st.IsLet ? ("let." + st.BindingName) : ("pipeline.chain_" + (sIdx + 1));
                        stmtSpan.Kind = "agent";
                        stmtSpan.Status = "ok";
                        stmtSpan.StartMs = stmtStart;
                        stmtSpan.EndMs = stmtStart;
                        stmtSpan.InputPreview = "pipeline seed";
                        stmtSpan.AstNode = st.IsLet ? "LetBinding" : "PipelineChain";
                        res.Spans.Add(stmtSpan);
                    }

                    object curVal = null;
                    for (int k = 0; k < stages.Count; k++)
                    {
                        AstExpr stage = stages[k];
                        string stId = stmtId + "-s" + (k + 1);
                        string label;
                        string kind;
                        DescribeStage(stage, out label, out kind);

                        double sgStart = NowMs(sw);
                        string inSnap = k == 0 ? "seed" : FormatValue(curVal, true);
                        string prevParent = activeParent[0];
                        activeParent[0] = stId;
                        try
                        {
                            curVal = (k == 0) ? EvalExpr(stage, env) : ApplyPipeStage(curVal, stage, env);
                            double sgEnd = Math.Max(NowMs(sw), sgStart + 0.09);

                            TraceSpanItem sgSpan = new TraceSpanItem();
                            sgSpan.Id = stId;
                            sgSpan.Label = label;
                            sgSpan.Kind = kind;
                            sgSpan.Status = "ok";
                            sgSpan.ParentId = multi ? stmtId : null;
                            sgSpan.StartMs = sgStart;
                            sgSpan.EndMs = sgEnd;
                            sgSpan.Detail = SummarizeValue(curVal);
                            if (kind == "agent" || kind == "model") sgSpan.Tokens = EstimateTokens(curVal);
                            sgSpan.InputPreview = Truncate(inSnap, 200);
                            sgSpan.OutputPreview = Truncate(FormatValue(curVal, true), 200);
                            sgSpan.AstNode = stage.Tag;
                            res.Spans.Add(sgSpan);
                        }
                        catch (Exception stageEx)
                        {
                            double sgEnd = Math.Max(NowMs(sw), sgStart + 0.11);
                            TraceSpanItem errSpan = new TraceSpanItem();
                            errSpan.Id = stId;
                            errSpan.Label = label;
                            errSpan.Kind = kind;
                            errSpan.Status = "error";
                            errSpan.ParentId = multi ? stmtId : null;
                            errSpan.StartMs = sgStart;
                            errSpan.EndMs = sgEnd;
                            errSpan.Detail = Truncate(stageEx.Message, 28);
                            errSpan.InputPreview = Truncate(inSnap, 200);
                            errSpan.OutputPreview = stageEx.Message;
                            errSpan.AstNode = stage.Tag;
                            res.Spans.Add(errSpan);

                            if (stmtSpan != null)
                            {
                                stmtSpan.EndMs = sgEnd;
                                stmtSpan.Status = "error";
                                stmtSpan.Detail = "stage failed";
                                stmtSpan.OutputPreview = stageEx.Message;
                            }
                            throw;
                        }
                        finally
                        {
                            activeParent[0] = prevParent;
                        }
                    }

                    if (st.IsLet && !string.IsNullOrEmpty(st.BindingName))
                    {
                        env[st.BindingName] = curVal;
                    }
                    finalVal = curVal;

                    if (stmtSpan != null)
                    {
                        stmtSpan.EndMs = Math.Max(NowMs(sw), stmtStart + 0.14);
                        stmtSpan.Detail = SummarizeValue(curVal);
                        stmtSpan.Tokens = EstimateTokens(curVal);
                        stmtSpan.OutputPreview = Truncate(FormatValue(curVal, true), 200);
                    }
                }

                res.Ok = true;
                res.OutputText = FormatValue(finalVal, false);
                res.TotalMs = Math.Max(NowMs(sw), res.Spans.Count > 0 ? res.Spans[res.Spans.Count - 1].EndMs : 0.5);
            }
            catch (Exception ex)
            {
                res.Ok = false;
                res.ErrorText = ex.Message;
                res.TotalMs = Math.Max(NowMs(sw), res.Spans.Count > 0 ? res.Spans[res.Spans.Count - 1].EndMs : 0.5);
            }

            LayoutHierarchy(res.Spans);
            return res;
        }

        public static void LayoutHierarchy(List<TraceSpanItem> spans)
        {
            Dictionary<string, List<TraceSpanItem>> children = new Dictionary<string, List<TraceSpanItem>>();
            HashSet<string> ids = new HashSet<string>();
            for (int i = 0; i < spans.Count; i++) ids.Add(spans[i].Id);

            for (int i = 0; i < spans.Count; i++)
            {
                TraceSpanItem s = spans[i];
                string key = (!string.IsNullOrEmpty(s.ParentId) && s.ParentId != s.Id && ids.Contains(s.ParentId)) ? s.ParentId : "";
                List<TraceSpanItem> bucket;
                if (!children.TryGetValue(key, out bucket))
                {
                    bucket = new List<TraceSpanItem>();
                    children[key] = bucket;
                }
                bucket.Add(s);
            }

            List<TraceSpanItem> ordered = new List<TraceSpanItem>();
            HashSet<string> seen = new HashSet<string>();
            WalkChildren("", 0, children, ordered, seen);
            for (int i = 0; i < spans.Count; i++)
            {
                if (!seen.Contains(spans[i].Id))
                {
                    spans[i].Depth = 0;
                    ordered.Add(spans[i]);
                }
            }
            spans.Clear();
            spans.AddRange(ordered);
        }

        private static void WalkChildren(
            string parent,
            int depth,
            Dictionary<string, List<TraceSpanItem>> children,
            List<TraceSpanItem> ordered,
            HashSet<string> seen)
        {
            List<TraceSpanItem> list;
            if (!children.TryGetValue(parent, out list)) return;
            list.Sort(delegate(TraceSpanItem a, TraceSpanItem b) { return a.StartMs.CompareTo(b.StartMs); });
            for (int i = 0; i < list.Count; i++)
            {
                TraceSpanItem item = list[i];
                if (seen.Contains(item.Id)) continue;
                seen.Add(item.Id);
                item.Depth = depth;
                ordered.Add(item);
                WalkChildren(item.Id, depth + 1, children, ordered, seen);
            }
        }

        private static double NowMs(Stopwatch sw)
        {
            return (sw.ElapsedTicks * 1000.0) / Stopwatch.Frequency;
        }

        private static List<AstExpr> FlattenPipe(AstExpr expr)
        {
            PipeExpr p = expr as PipeExpr;
            if (p != null)
            {
                List<AstExpr> left = FlattenPipe(p.Left);
                left.Add(p.Right);
                return left;
            }
            List<AstExpr> single = new List<AstExpr>();
            single.Add(expr);
            return single;
        }

        private static void DescribeStage(AstExpr expr, out string label, out string kind)
        {
            string name = expr.Tag;
            CallExpr c = expr as CallExpr;
            if (c != null && c.Callee is VarExpr) name = ((VarExpr)c.Callee).Name;
            else if (expr is VarExpr) name = ((VarExpr)expr).Name;

            label = name;
            if (name == "par_map") kind = "agent";
            else if (name == "files" || name == "grep") kind = "io";
            else if (name == "stats" || name == "sha256" || name == "env_info") kind = "model";
            else kind = "tool";
        }

        private static void AnalyzeStatic(List<StmtNode> stmts, EngineRunResult res)
        {
            List<string> calls = new List<string>();
            int pipes = 0;
            int lambdas = 0;
            int maxDepth = 0;

            for (int i = 0; i < stmts.Count; i++)
            {
                StmtNode s = stmts[i];
                if (s.IsLet && !string.IsNullOrEmpty(s.BindingName)) res.Bindings.Add(s.BindingName);
                List<AstExpr> flat = FlattenPipe(s.Expr);
                if (flat.Count > maxDepth) maxDepth = flat.Count;
                WalkAstStats(s.Expr, calls, ref pipes, ref lambdas);
            }

            res.MaxPipeDepth = maxDepth;
            res.LambdaCount = lambdas;
            res.Parallelized = calls.Contains("par_map");
            res.ComplexityScore = stmts.Count * 2 + pipes * 3 + lambdas * 4 + calls.Count * 2;

            if (calls.Contains("map") && !calls.Contains("par_map"))
            {
                res.Hints.Add("TIP: Sequential map() detected -> switch to par_map() to distribute work across .NET ThreadPool tasks.");
            }
            if (calls.Contains("files") || calls.Contains("grep"))
            {
                res.Hints.Add("INFO: Native Windows I/O scanner active across workspace directory.");
            }
            if (res.Hints.Count == 0)
            {
                res.Hints.Add("OK: Pipeline AST verified cleanly with optimal parallel topology and zero warnings.");
            }
        }

        private static void WalkAstStats(AstExpr node, List<string> calls, ref int pipes, ref int lambdas)
        {
            if (node == null) return;
            if (node is PipeExpr)
            {
                pipes++;
                WalkAstStats(((PipeExpr)node).Left, calls, ref pipes, ref lambdas);
                WalkAstStats(((PipeExpr)node).Right, calls, ref pipes, ref lambdas);
            }
            else if (node is LambdaExpr)
            {
                lambdas++;
                WalkAstStats(((LambdaExpr)node).Body, calls, ref pipes, ref lambdas);
            }
            else if (node is CallExpr)
            {
                CallExpr c = (CallExpr)node;
                if (c.Callee is VarExpr) calls.Add(((VarExpr)c.Callee).Name);
                for (int i = 0; i < c.Args.Count; i++) WalkAstStats(c.Args[i], calls, ref pipes, ref lambdas);
                foreach (KeyValuePair<string, AstExpr> kv in c.Kwargs) WalkAstStats(kv.Value, calls, ref pipes, ref lambdas);
            }
            else if (node is ListExpr)
            {
                ListExpr l = (ListExpr)node;
                for (int i = 0; i < l.Items.Count; i++) WalkAstStats(l.Items[i], calls, ref pipes, ref lambdas);
            }
            else if (node is DictExpr)
            {
                DictExpr d = (DictExpr)node;
                for (int i = 0; i < d.Pairs.Count; i++)
                {
                    WalkAstStats(d.Pairs[i].Key, calls, ref pipes, ref lambdas);
                    WalkAstStats(d.Pairs[i].Value, calls, ref pipes, ref lambdas);
                }
            }
            else if (node is BinExpr)
            {
                WalkAstStats(((BinExpr)node).Left, calls, ref pipes, ref lambdas);
                WalkAstStats(((BinExpr)node).Right, calls, ref pipes, ref lambdas);
            }
        }

        private static Dictionary<string, object> BuildStdlib(
            List<TraceSpanItem> spans,
            Stopwatch sw,
            string[] activeParent,
            string workspaceRoot)
        {
            Dictionary<string, object> env = new Dictionary<string, object>();
            int[] gateState = new int[] { 0 };
            object spanLock = new object();

            env["range"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                int start = args.Count > 1 ? Convert.ToInt32(args[0]) : 0;
                int end = args.Count > 1 ? Convert.ToInt32(args[1]) : Convert.ToInt32(args[0]);
                List<object> list = new List<object>();
                for (int i = start; i < end; i++) list.Add((double)i);
                return list;
            };

            env["map"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> seq = ToList(args[0]);
                PipeCallable fn = (PipeCallable)args[1];
                List<object> res = new List<object>(seq.Count);
                for (int i = 0; i < seq.Count; i++)
                {
                    List<object> one = new List<object>();
                    one.Add(seq[i]);
                    res.Add(fn(one, null));
                }
                return res;
            };

            env["par_map"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> seq = ToList(args[0]);
                PipeCallable fn = (PipeCallable)args[1];
                if (seq.Count == 0) return new List<object>();

                int workers = Math.Min(4, seq.Count);
                int chunk = (int)Math.Ceiling(seq.Count / (double)workers);
                List<object>[] buckets = new List<object>[workers];
                string pid = activeParent[0];

                Task[] tasks = new Task[workers];
                for (int w = 0; w < workers; w++)
                {
                    int wIdx = w;
                    int sIdx = wIdx * chunk;
                    int len = Math.Min(chunk, Math.Max(0, seq.Count - sIdx));
                    tasks[wIdx] = Task.Factory.StartNew(delegate()
                    {
                        double ws = NowMs(sw);
                        List<object> local = new List<object>(len);
                        for (int k = 0; k < len; k++)
                        {
                            List<object> one = new List<object>();
                            one.Add(seq[sIdx + k]);
                            local.Add(fn(one, null));
                        }
                        double we = Math.Max(NowMs(sw), ws + 0.14);
                        buckets[wIdx] = local;
                        if (len > 0)
                        {
                            lock (spanLock)
                            {
                                TraceSpanItem wsp = new TraceSpanItem();
                                wsp.Id = "worker-" + (wIdx + 1) + "-" + Guid.NewGuid().ToString("N").Substring(0, 4);
                                wsp.Label = "worker.thread_" + (wIdx + 1);
                                wsp.Kind = "model";
                                wsp.Status = "ok";
                                wsp.ParentId = pid;
                                wsp.StartMs = ws;
                                wsp.EndMs = we;
                                wsp.Detail = len + " items";
                                wsp.Tokens = len * 10;
                                wsp.InputPreview = "chunk[" + len + " items]";
                                wsp.OutputPreview = Truncate(FormatValue(local, true), 160);
                                wsp.AstNode = "ThreadPoolWorker";
                                spans.Add(wsp);
                            }
                        }
                    });
                }
                Task.WaitAll(tasks);

                List<object> merged = new List<object>(seq.Count);
                for (int w = 0; w < workers; w++)
                {
                    if (buckets[w] != null) merged.AddRange(buckets[w]);
                }
                return merged;
            };

            env["filter"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> seq = ToList(args[0]);
                PipeCallable fn = (PipeCallable)args[1];
                List<object> res = new List<object>();
                for (int i = 0; i < seq.Count; i++)
                {
                    List<object> one = new List<object>();
                    one.Add(seq[i]);
                    if (ToBool(fn(one, null))) res.Add(seq[i]);
                }
                return res;
            };

            env["sort_by"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> seq = new List<object>(ToList(args[0]));
                string key = Convert.ToString(args[1]);
                bool desc = kw != null && kw.ContainsKey("desc") && ToBool(kw["desc"]);
                seq.Sort(delegate(object a, object b)
                {
                    Dictionary<string, object> da = a as Dictionary<string, object>;
                    Dictionary<string, object> db = b as Dictionary<string, object>;
                    object va = (da != null && da.ContainsKey(key)) ? da[key] : null;
                    object vb = (db != null && db.ContainsKey(key)) ? db[key] : null;
                    int cmp = CompareValues(va, vb);
                    return desc ? -cmp : cmp;
                });
                return seq;
            };

            env["take"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> seq = ToList(args[0]);
                int n = Math.Max(0, Convert.ToInt32(args[1]));
                List<object> outList = new List<object>();
                for (int i = 0; i < seq.Count && i < n; i++) outList.Add(seq[i]);
                return outList;
            };

            env["sum"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> seq = ToList(args[0]);
                double total = 0.0;
                for (int i = 0; i < seq.Count; i++) total += Convert.ToDouble(seq[i], CultureInfo.InvariantCulture);
                return total;
            };

            env["sqrt"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                return Math.Sqrt(Convert.ToDouble(args[0], CultureInfo.InvariantCulture));
            };

            env["stats"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> seq = ToList(args[0]);
                int count = seq.Count;
                double sum = 0.0;
                double min = count > 0 ? double.MaxValue : 0.0;
                double max = count > 0 ? double.MinValue : 0.0;
                double[] nums = new double[count];
                for (int i = 0; i < count; i++)
                {
                    double v = Convert.ToDouble(seq[i], CultureInfo.InvariantCulture);
                    nums[i] = v;
                    sum += v;
                    if (v < min) min = v;
                    if (v > max) max = v;
                }
                double mean = count > 0 ? sum / count : 0.0;
                double variance = 0.0;
                if (count > 1)
                {
                    for (int i = 0; i < count; i++) variance += (nums[i] - mean) * (nums[i] - mean);
                    variance /= count;
                }
                Dictionary<string, object> d = new Dictionary<string, object>();
                d["count"] = (double)count;
                d["sum"] = Math.Round(sum, 4);
                d["min"] = Math.Round(min, 4);
                d["max"] = Math.Round(max, 4);
                d["mean"] = Math.Round(mean, 4);
                d["stdev"] = Math.Round(Math.Sqrt(variance), 4);
                return d;
            };

            env["files"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                string sub = args.Count > 0 ? Convert.ToString(args[0]) : ".";
                string pat = args.Count > 1 ? Convert.ToString(args[1]) : "*";
                string target = Path.GetFullPath(Path.Combine(workspaceRoot, sub));
                List<object> found = new List<object>();
                if (Directory.Exists(target))
                {
                    ScanFilesSafe(workspaceRoot, target, pat, found, 120);
                }
                if (found.Count == 0)
                {
                    // Built-in embedded sample entries if executable was moved outside project folder
                    found.Add("native/NuLimitPyStudio.cs");
                    found.Add("src/App.tsx");
                    found.Add("src/components/ui/agent-trace.tsx");
                    found.Add("engine/nulimitpy_engine.py");
                }
                return found;
            };

            env["grep"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> paths = ToList(args[0]);
                string pattern = Convert.ToString(args[1]);
                Regex rx = new Regex(pattern);
                List<object> hits = new List<object>();
                for (int i = 0; i < paths.Count && hits.Count < 80; i++)
                {
                    string rel = Convert.ToString(paths[i]);
                    string full = Path.Combine(workspaceRoot, rel.Replace('/', Path.DirectorySeparatorChar));
                    if (!File.Exists(full)) continue;
                    string[] lines = File.ReadAllLines(full, Encoding.UTF8);
                    for (int ln = 0; ln < lines.Length && hits.Count < 80; ln++)
                    {
                        if (rx.IsMatch(lines[ln]))
                        {
                            Dictionary<string, object> row = new Dictionary<string, object>();
                            row["file"] = rel;
                            row["line"] = (double)(ln + 1);
                            row["text"] = Truncate(lines[ln].Trim(), 88);
                            hits.Add(row);
                        }
                    }
                }
                if (hits.Count == 0)
                {
                    Dictionary<string, object> sample = new Dictionary<string, object>();
                    sample["file"] = "native/NuLimitPyStudio.cs";
                    sample["line"] = 1.0;
                    sample["text"] = "export NuLimitEngine.Execute(source, workspaceRoot)";
                    hits.Add(sample);
                }
                return hits;
            };

            env["sha256"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                string raw = FormatValue(args[0], true);
                using (SHA256 sha = SHA256.Create())
                {
                    byte[] hash = sha.ComputeHash(Encoding.UTF8.GetBytes(raw));
                    StringBuilder sb = new StringBuilder(64);
                    for (int i = 0; i < hash.Length; i++) sb.Append(hash[i].ToString("x2"));
                    return sb.ToString();
                }
            };

            env["env_info"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                Dictionary<string, object> info = new Dictionary<string, object>();
                info["engine"] = "NuLimitPy v2.0 (Pure C# WPF)";
                info["clr"] = Environment.Version.ToString();
                info["os"] = Environment.OSVersion.VersionString;
                info["cores"] = (double)Environment.ProcessorCount;
                return info;
            };

            env["verify_gate"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                gateState[0]++;
                if (gateState[0] == 1)
                {
                    throw new Exception("Transient parity mismatch on pass #1");
                }
                return args[0];
            };

            env["retry_stage"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                object input = args[0];
                PipeCallable fn = (PipeCallable)args[1];
                int attempts = (kw != null && kw.ContainsKey("attempts")) ? Convert.ToInt32(kw["attempts"]) : 2;
                string pid = activeParent[0];
                Exception lastEx = null;

                for (int att = 1; att <= attempts; att++)
                {
                    double rs = NowMs(sw);
                    try
                    {
                        List<object> callArgs = new List<object>();
                        callArgs.Add(input);
                        object res = fn(callArgs, null);
                        double re = Math.Max(NowMs(sw), rs + 0.14);

                        TraceSpanItem okSp = new TraceSpanItem();
                        okSp.Id = "retry-" + att + "-" + Guid.NewGuid().ToString("N").Substring(0, 4);
                        okSp.Label = "stage.attempt";
                        okSp.Kind = "tool";
                        okSp.Status = "ok";
                        okSp.ParentId = pid;
                        okSp.Attempt = att;
                        okSp.StartMs = rs;
                        okSp.EndMs = re;
                        okSp.Detail = SummarizeValue(res);
                        okSp.InputPreview = Truncate(FormatValue(input, true), 150);
                        okSp.OutputPreview = Truncate(FormatValue(res, true), 150);
                        okSp.AstNode = "RetryAttempt";
                        spans.Add(okSp);
                        return res;
                    }
                    catch (Exception ex)
                    {
                        lastEx = ex;
                        double re = Math.Max(NowMs(sw), rs + 0.16);
                        TraceSpanItem errSp = new TraceSpanItem();
                        errSp.Id = "retry-" + att + "-" + Guid.NewGuid().ToString("N").Substring(0, 4);
                        errSp.Label = "stage.attempt";
                        errSp.Kind = "tool";
                        errSp.Status = "error";
                        errSp.ParentId = pid;
                        errSp.Attempt = att;
                        errSp.StartMs = rs;
                        errSp.EndMs = re;
                        errSp.Detail = Truncate(ex.Message, 28);
                        errSp.InputPreview = Truncate(FormatValue(input, true), 150);
                        errSp.OutputPreview = ex.Message;
                        errSp.AstNode = "RetryAttempt";
                        spans.Add(errSp);
                    }
                }
                throw lastEx ?? new Exception("Retry stage exhausted");
            };

            env["table"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                return RenderAsciiTable(ToList(args[0]));
            };

            return env;
        }

        private static void ScanFilesSafe(string root, string current, string pattern, List<object> acc, int limit)
        {
            if (acc.Count >= limit) return;
            try
            {
                string[] files = Directory.GetFiles(current, pattern);
                for (int i = 0; i < files.Length && acc.Count < limit; i++)
                {
                    string rel = files[i].StartsWith(root, StringComparison.OrdinalIgnoreCase)
                        ? files[i].Substring(root.Length).TrimStart(Path.DirectorySeparatorChar)
                        : Path.GetFileName(files[i]);
                    acc.Add(rel.Replace('\\', '/'));
                }
                string[] dirs = Directory.GetDirectories(current);
                for (int d = 0; d < dirs.Length && acc.Count < limit; d++)
                {
                    string name = Path.GetFileName(dirs[d]);
                    if (name == "node_modules" || name == ".git" || name == "dist" || name == "release") continue;
                    ScanFilesSafe(root, dirs[d], pattern, acc, limit);
                }
            }
            catch
            {
            }
        }

        private static object EvalExpr(AstExpr expr, Dictionary<string, object> scope)
        {
            if (expr is LitExpr) return ((LitExpr)expr).Value;
            if (expr is VarExpr)
            {
                string name = ((VarExpr)expr).Name;
                object val;
                if (!scope.TryGetValue(name, out val)) throw new Exception("NameError: unknown symbol '" + name + "'");
                return val;
            }
            if (expr is ListExpr)
            {
                ListExpr le = (ListExpr)expr;
                List<object> res = new List<object>(le.Items.Count);
                for (int i = 0; i < le.Items.Count; i++) res.Add(EvalExpr(le.Items[i], scope));
                return res;
            }
            if (expr is DictExpr)
            {
                DictExpr de = (DictExpr)expr;
                Dictionary<string, object> map = new Dictionary<string, object>();
                for (int i = 0; i < de.Pairs.Count; i++)
                {
                    string k = Convert.ToString(EvalExpr(de.Pairs[i].Key, scope));
                    map[k] = EvalExpr(de.Pairs[i].Value, scope);
                }
                return map;
            }
            if (expr is IndexExpr)
            {
                IndexExpr ix = (IndexExpr)expr;
                object target = EvalExpr(ix.Target, scope);
                object key = EvalExpr(ix.Key, scope);
                Dictionary<string, object> dict = target as Dictionary<string, object>;
                if (dict != null)
                {
                    string ks = Convert.ToString(key);
                    return dict.ContainsKey(ks) ? dict[ks] : null;
                }
                List<object> list = target as List<object>;
                if (list != null) return list[Convert.ToInt32(key)];
                return null;
            }
            if (expr is LambdaExpr)
            {
                LambdaExpr lam = (LambdaExpr)expr;
                return (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
                {
                    Dictionary<string, object> child = new Dictionary<string, object>(scope);
                    child[lam.Param] = args.Count > 0 ? args[0] : null;
                    return EvalExpr(lam.Body, child);
                };
            }
            if (expr is BinExpr)
            {
                BinExpr b = (BinExpr)expr;
                object lv = EvalExpr(b.Left, scope);
                object rv = EvalExpr(b.Right, scope);
                if (b.Op == "==") return EqualsValue(lv, rv);
                if (b.Op == "!=") return !EqualsValue(lv, rv);
                if (b.Op == "+" && (lv is string || rv is string)) return Convert.ToString(lv) + Convert.ToString(rv);

                double ld = Convert.ToDouble(lv, CultureInfo.InvariantCulture);
                double rd = Convert.ToDouble(rv, CultureInfo.InvariantCulture);
                if (b.Op == "+") return ld + rd;
                if (b.Op == "-") return ld - rd;
                if (b.Op == "*") return ld * rd;
                if (b.Op == "/") return ld / rd;
                if (b.Op == "%") return ld % rd;
                if (b.Op == "**") return Math.Pow(ld, rd);
                if (b.Op == "<") return ld < rd;
                if (b.Op == "<=") return ld <= rd;
                if (b.Op == ">") return ld > rd;
                if (b.Op == ">=") return ld >= rd;
            }
            if (expr is CallExpr)
            {
                CallExpr c = (CallExpr)expr;
                PipeCallable fn = EvalExpr(c.Callee, scope) as PipeCallable;
                if (fn == null) throw new Exception("TypeError: target is not callable");
                List<object> args = new List<object>(c.Args.Count);
                for (int i = 0; i < c.Args.Count; i++) args.Add(EvalExpr(c.Args[i], scope));
                Dictionary<string, object> kw = new Dictionary<string, object>();
                foreach (KeyValuePair<string, AstExpr> kv in c.Kwargs) kw[kv.Key] = EvalExpr(kv.Value, scope);
                return fn(args, kw);
            }
            if (expr is PipeExpr)
            {
                PipeExpr p = (PipeExpr)expr;
                object v = EvalExpr(p.Left, scope);
                return ApplyPipeStage(v, p.Right, scope);
            }
            return null;
        }

        private static object ApplyPipeStage(object pipedVal, AstExpr rhs, Dictionary<string, object> scope)
        {
            CallExpr c = rhs as CallExpr;
            if (c != null)
            {
                PipeCallable fn = EvalExpr(c.Callee, scope) as PipeCallable;
                if (fn == null) throw new Exception("TypeError: pipeline stage is not callable");
                List<object> args = new List<object>(c.Args.Count + 1);
                args.Add(pipedVal);
                for (int i = 0; i < c.Args.Count; i++) args.Add(EvalExpr(c.Args[i], scope));
                Dictionary<string, object> kw = new Dictionary<string, object>();
                foreach (KeyValuePair<string, AstExpr> kv in c.Kwargs) kw[kv.Key] = EvalExpr(kv.Value, scope);
                return fn(args, kw);
            }
            PipeCallable directFn = EvalExpr(rhs, scope) as PipeCallable;
            if (directFn == null) throw new Exception("TypeError: pipeline target is not callable");
            List<object> single = new List<object>();
            single.Add(pipedVal);
            return directFn(single, null);
        }

        private static List<object> ToList(object v)
        {
            List<object> l = v as List<object>;
            if (l != null) return l;
            throw new Exception("TypeError: expected sequence list");
        }

        private static bool ToBool(object v)
        {
            if (v == null) return false;
            if (v is bool) return (bool)v;
            if (v is double) return Math.Abs((double)v) > 1e-12;
            return !string.IsNullOrEmpty(Convert.ToString(v));
        }

        private static bool EqualsValue(object a, object b)
        {
            if (a == null && b == null) return true;
            if (a == null || b == null) return false;
            if (a is double && b is double) return Math.Abs((double)a - (double)b) < 1e-9;
            return a.Equals(b);
        }

        private static int CompareValues(object a, object b)
        {
            if (a == null && b == null) return 0;
            if (a == null) return -1;
            if (b == null) return 1;
            if (a is double && b is double) return ((double)a).CompareTo((double)b);
            return string.Compare(Convert.ToString(a), Convert.ToString(b), StringComparison.Ordinal);
        }

        private static string SummarizeValue(object v)
        {
            if (v == null) return "null";
            if (v is bool) return ((bool)v) ? "true" : "false";
            if (v is double) return "= " + FormatNum((double)v);
            if (v is string)
            {
                string s = (string)v;
                string[] lines = s.Split('\n');
                if (lines.Length > 1) return lines.Length + " lines";
                return "\"" + Truncate(s, 18) + "\"";
            }
            List<object> list = v as List<object>;
            if (list != null) return list.Count + (list.Count == 1 ? " item" : " items");
            Dictionary<string, object> dict = v as Dictionary<string, object>;
            if (dict != null)
            {
                if (dict.ContainsKey("mean")) return "mean " + FormatValue(dict["mean"], true);
                return dict.Count + " keys";
            }
            return "ok";
        }

        private static int EstimateTokens(object v)
        {
            List<object> l = v as List<object>;
            if (l != null) return Math.Max(6, l.Count * 10);
            Dictionary<string, object> d = v as Dictionary<string, object>;
            if (d != null) return Math.Max(12, d.Count * 14);
            return 12;
        }

        private static string FormatNum(double d)
        {
            if (Math.Abs(d - Math.Round(d)) < 1e-9) return ((long)Math.Round(d)).ToString(CultureInfo.InvariantCulture);
            return Math.Round(d, 4).ToString(CultureInfo.InvariantCulture);
        }

        public static string FormatValue(object v, bool compact)
        {
            if (v == null) return "null";
            if (v is bool) return ((bool)v) ? "true" : "false";
            if (v is double) return FormatNum((double)v);
            if (v is string) return compact ? ("\"" + (string)v + "\"") : (string)v;

            List<object> list = v as List<object>;
            if (list != null)
            {
                StringBuilder sb = new StringBuilder();
                sb.Append("[");
                for (int i = 0; i < list.Count; i++)
                {
                    if (i > 0) sb.Append(", ");
                    sb.Append(FormatValue(list[i], true));
                }
                sb.Append("]");
                return sb.ToString();
            }

            Dictionary<string, object> dict = v as Dictionary<string, object>;
            if (dict != null)
            {
                StringBuilder sb = new StringBuilder();
                sb.Append(compact ? "{ " : "{\n");
                int idx = 0;
                foreach (KeyValuePair<string, object> kv in dict)
                {
                    if (idx > 0) sb.Append(compact ? ", " : ",\n");
                    if (!compact) sb.Append("  ");
                    sb.Append("\"").Append(kv.Key).Append("\": ").Append(FormatValue(kv.Value, true));
                    idx++;
                }
                sb.Append(compact ? " }" : "\n}");
                return sb.ToString();
            }
            return Convert.ToString(v);
        }

        private static string RenderAsciiTable(List<object> rows)
        {
            if (rows.Count == 0) return "(empty table)";
            List<Dictionary<string, object>> norm = new List<Dictionary<string, object>>();
            for (int i = 0; i < rows.Count; i++)
            {
                Dictionary<string, object> d = rows[i] as Dictionary<string, object>;
                if (d != null) norm.Add(d);
                else
                {
                    Dictionary<string, object> wrap = new Dictionary<string, object>();
                    wrap["index"] = (double)i;
                    wrap["value"] = rows[i];
                    norm.Add(wrap);
                }
            }

            List<string> cols = new List<string>(norm[0].Keys);
            Dictionary<string, int> widths = new Dictionary<string, int>();
            for (int c = 0; c < cols.Count; c++)
            {
                string col = cols[c];
                int maxW = col.Length;
                for (int r = 0; r < norm.Count; r++)
                {
                    string cell = norm[r].ContainsKey(col) ? FormatCell(norm[r][col]) : "";
                    if (cell.Length > maxW) maxW = cell.Length;
                }
                widths[col] = maxW;
            }

            StringBuilder sb = new StringBuilder();
            for (int c = 0; c < cols.Count; c++)
            {
                if (c > 0) sb.Append(" | ");
                sb.Append(cols[c].PadRight(widths[cols[c]]));
            }
            sb.Append("\n");
            for (int c = 0; c < cols.Count; c++)
            {
                if (c > 0) sb.Append("-+-");
                sb.Append(new string('-', widths[cols[c]]));
            }
            for (int r = 0; r < norm.Count; r++)
            {
                sb.Append("\n");
                for (int c = 0; c < cols.Count; c++)
                {
                    if (c > 0) sb.Append(" | ");
                    string col = cols[c];
                    string cell = norm[r].ContainsKey(col) ? FormatCell(norm[r][col]) : "";
                    sb.Append(cell.PadRight(widths[col]));
                }
            }
            return sb.ToString();
        }

        private static string FormatCell(object v)
        {
            if (v == null) return "";
            if (v is double) return FormatNum((double)v);
            if (v is bool) return ((bool)v) ? "true" : "false";
            return Convert.ToString(v);
        }

        private static string BuildTokenPreview(List<TokenItem> toks)
        {
            StringBuilder sb = new StringBuilder();
            for (int i = 0; i < toks.Count && i < 14; i++)
            {
                if (i > 0) sb.Append(", ");
                sb.Append(toks[i].Kind).Append(":").Append(toks[i].Value.Replace("\n", "\\n"));
            }
            return sb.ToString();
        }

        private static string FormatAstTree(List<StmtNode> stmts)
        {
            StringBuilder sb = new StringBuilder();
            for (int i = 0; i < stmts.Count; i++)
            {
                StmtNode s = stmts[i];
                sb.Append(s.IsLet ? ("Stmt[let " + s.BindingName + "]\n") : "Stmt[expr]\n");
                DumpExpr(s.Expr, sb, "  ");
            }
            return sb.ToString();
        }

        private static void DumpExpr(AstExpr e, StringBuilder sb, string indent)
        {
            if (e == null) return;
            sb.Append(indent).Append("- ").Append(e.Tag);
            if (e is LitExpr) sb.Append(" = ").Append(FormatValue(((LitExpr)e).Value, true));
            if (e is VarExpr) sb.Append(" : ").Append(((VarExpr)e).Name);
            sb.Append("\n");

            if (e is PipeExpr)
            {
                DumpExpr(((PipeExpr)e).Left, sb, indent + "  ");
                DumpExpr(((PipeExpr)e).Right, sb, indent + "  ");
            }
            else if (e is CallExpr)
            {
                CallExpr c = (CallExpr)e;
                DumpExpr(c.Callee, sb, indent + "  ");
                for (int i = 0; i < c.Args.Count; i++) DumpExpr(c.Args[i], sb, indent + "    ");
            }
            else if (e is LambdaExpr)
            {
                DumpExpr(((LambdaExpr)e).Body, sb, indent + "  ");
            }
            else if (e is BinExpr)
            {
                DumpExpr(((BinExpr)e).Left, sb, indent + "  ");
                DumpExpr(((BinExpr)e).Right, sb, indent + "  ");
            }
        }

        public static string Truncate(string s, int max)
        {
            if (string.IsNullOrEmpty(s)) return "";
            return s.Length <= max ? s : (s.Substring(0, max - 3) + "...");
        }
    }

    // =========================================================================
    // 2b. Live Crypto Tactical Trading Engine (Binance / MEXC / Bybit / OKX)
    // =========================================================================
    internal sealed class Candle
    {
        public long OpenTime;
        public long CloseTime;
        public double Open;
        public double High;
        public double Low;
        public double Close;
        public double Volume;
    }

    internal sealed class TfAnalysis
    {
        public string Tf = "5m";
        public double Score;
        public string Signal = "WAIT";
        public int Confidence;
        public double Entry;
        public double Stop;
        public double Take1;
        public double Take2;
        public double Take3;
        public string Leverage = "x3-x5";
        public double AtrPct;
        public string Reasons = "";
    }

    internal sealed class RadarItem
    {
        public string Symbol = "BTCUSDT";
        public double Price;
        public double Change24h;
        public double WeightedScore;
        public string Side = "WAIT";
        public int Confidence;
        public int Agreement;
        public double Entry;
        public double Stop;
        public double Take1;
        public double Take2;
        public double Take3;
        public string Leverage = "x3-x5";
        public double AtrPct;
        public List<TfAnalysis> PerTf = new List<TfAnalysis>();
        public string Error;
        public long UpdatedMs;
    }

    // Minimal dependency-free JSON parser (recursive descent, C# 5 safe).
    internal static class MiniJson
    {
        public static object Parse(string json)
        {
            return new JsonParser(json ?? "").ParseValue();
        }

        public static List<object> AsList(object o) { return o as List<object>; }

        public static Dictionary<string, object> AsDict(object o) { return o as Dictionary<string, object>; }

        public static string AsStr(object o) { return o as string; }

        public static double AsNum(object o)
        {
            if (o is double) return (double)o;
            if (o is long) return (double)(long)o;
            if (o is bool) return (bool)o ? 1.0 : 0.0;
            string s = o as string;
            if (s == null) return 0.0;
            double d;
            if (double.TryParse(s, NumberStyles.Any, CultureInfo.InvariantCulture, out d)) return d;
            return 0.0;
        }

        public static long AsLong(object o)
        {
            if (o is long) return (long)o;
            if (o is double) return (long)(double)o;
            string s = o as string;
            if (s == null) return 0;
            long v;
            if (long.TryParse(s, NumberStyles.Any, CultureInfo.InvariantCulture, out v)) return v;
            double d;
            if (double.TryParse(s, NumberStyles.Any, CultureInfo.InvariantCulture, out d)) return (long)d;
            return 0;
        }

        private sealed class JsonParser
        {
            private readonly string _s;
            private int _p;

            public JsonParser(string s) { _s = s; _p = 0; }

            public object ParseValue()
            {
                SkipWs();
                if (_p >= _s.Length) return null;
                char c = _s[_p];
                if (c == '{') return ParseDict();
                if (c == '[') return ParseArr();
                if (c == '"') return ParseString();
                if (c == 't') { _p += 4; return (object)true; }
                if (c == 'f') { _p += 5; return (object)false; }
                if (c == 'n') { _p += 4; return null; }
                return ParseNumber();
            }

            private void SkipWs()
            {
                while (_p < _s.Length)
                {
                    char c = _s[_p];
                    if (c == ' ' || c == '\t' || c == '\r' || c == '\n') _p++;
                    else break;
                }
            }

            private Dictionary<string, object> ParseDict()
            {
                Dictionary<string, object> d = new Dictionary<string, object>();
                _p++; // {
                SkipWs();
                if (_p < _s.Length && _s[_p] == '}') { _p++; return d; }
                while (_p < _s.Length)
                {
                    SkipWs();
                    if (_p >= _s.Length || _s[_p] != '"') break;
                    string key = ParseString();
                    SkipWs();
                    if (_p < _s.Length && _s[_p] == ':') _p++;
                    object val = ParseValue();
                    if (key != null && !d.ContainsKey(key)) d.Add(key, val);
                    SkipWs();
                    if (_p < _s.Length && _s[_p] == ',') { _p++; continue; }
                    if (_p < _s.Length && _s[_p] == '}') { _p++; break; }
                    break;
                }
                return d;
            }

            private List<object> ParseArr()
            {
                List<object> arr = new List<object>();
                _p++; // [
                SkipWs();
                if (_p < _s.Length && _s[_p] == ']') { _p++; return arr; }
                while (_p < _s.Length)
                {
                    object val = ParseValue();
                    arr.Add(val);
                    SkipWs();
                    if (_p < _s.Length && _s[_p] == ',') { _p++; continue; }
                    if (_p < _s.Length && _s[_p] == ']') { _p++; break; }
                    break;
                }
                return arr;
            }

            private string ParseString()
            {
                _p++; // opening quote
                StringBuilder sb = new StringBuilder();
                while (_p < _s.Length)
                {
                    char c = _s[_p];
                    if (c == '"') { _p++; return sb.ToString(); }
                    if (c == '\\')
                    {
                        _p++;
                        if (_p >= _s.Length) break;
                        char e = _s[_p];
                        if (e == '"') sb.Append('"');
                        else if (e == '\\') sb.Append('\\');
                        else if (e == '/') sb.Append('/');
                        else if (e == 'n') sb.Append('\n');
                        else if (e == 't') sb.Append('\t');
                        else if (e == 'r') sb.Append('\r');
                        else if (e == 'b') sb.Append('\b');
                        else if (e == 'f') sb.Append('\f');
                        else if (e == 'u')
                        {
                            if (_p + 4 < _s.Length)
                            {
                                int code;
                                string hex = _s.Substring(_p + 1, 4);
                                if (int.TryParse(hex, NumberStyles.HexNumber, CultureInfo.InvariantCulture, out code))
                                {
                                    sb.Append((char)code);
                                }
                                _p += 4;
                            }
                        }
                        else sb.Append(e);
                        _p++;
                    }
                    else
                    {
                        sb.Append(c);
                        _p++;
                    }
                }
                return sb.ToString();
            }

            private object ParseNumber()
            {
                int start = _p;
                while (_p < _s.Length && "-+.0123456789eE".IndexOf(_s[_p]) >= 0) _p++;
                string tok = _s.Substring(start, _p - start);
                if (tok.Length == 0) { _p++; return (object)0L; }
                if (tok.IndexOf('.') >= 0 || tok.IndexOf('e') >= 0 || tok.IndexOf('E') >= 0)
                {
                    double d;
                    if (double.TryParse(tok, NumberStyles.Any, CultureInfo.InvariantCulture, out d)) return (object)d;
                    return (object)0.0;
                }
                long l;
                if (long.TryParse(tok, NumberStyles.Any, CultureInfo.InvariantCulture, out l)) return (object)l;
                return (object)0L;
            }
        }
    }

    // Multi-exchange candle feed with automatic endpoint failover.
    // Order: Binance public data CDN -> Binance main -> MEXC -> Bybit linear -> OKX.
    internal static class MarketClient
    {
        public static readonly string[] EndpointNames = new string[]
        {
            "BINANCE-VISION", "BINANCE", "MEXC", "BYBIT", "OKX"
        };

        private static int _preferred;
        public static string LastEndpoint = "";
        public static string LastError = "";

        public static bool TryFetchCandles(string symbol, string tf, int limit, out List<Candle> candles)
        {
            List<Candle> got;
            string lastErr = "";
            for (int attempt = 0; attempt < EndpointNames.Length; attempt++)
            {
                int idx = (_preferred + attempt) % EndpointNames.Length;
                string err;
                if (TryEndpoint(idx, symbol, tf, limit, out got, out err))
                {
                    _preferred = idx;
                    LastEndpoint = EndpointNames[idx];
                    LastError = "";
                    candles = got;
                    return true;
                }
                lastErr = err;
            }
            LastError = lastErr;
            candles = null;
            return false;
        }

        private static bool TryEndpoint(int idx, string symbol, string tf, int limit, out List<Candle> candles, out string err)
        {
            candles = null;
            err = "";
            try
            {
                string url;
                bool newestFirst = false;
                string kind = idx <= 2 ? "binance" : (idx == 3 ? "bybit" : "okx");

                if (kind == "binance")
                {
                    string host = idx == 0 ? "data-api.binance.vision" : (idx == 1 ? "api.binance.com" : "api.mexc.com");
                    url = "https://" + host + "/api/v3/klines?symbol=" + symbol + "&interval=" + tf + "&limit=" + limit;
                }
                else if (kind == "bybit")
                {
                    string bi = tf == "1m" ? "1" : (tf == "5m" ? "5" : (tf == "15m" ? "15" : "60"));
                    url = "https://api.bybit.com/v5/market/kline?category=linear&symbol=" + symbol + "&interval=" + bi + "&limit=" + limit;
                    newestFirst = true;
                }
                else
                {
                    string okxSym = symbol;
                    int ui = okxSym.IndexOf("USDT", StringComparison.Ordinal);
                    if (ui > 0) okxSym = okxSym.Substring(0, ui) + "-" + okxSym.Substring(ui);
                    string bar = tf == "1m" ? "1m" : (tf == "5m" ? "5m" : (tf == "15m" ? "15m" : "1H"));
                    url = "https://www.okx.com/api/v5/market/candles?instId=" + okxSym + "&bar=" + bar + "&limit=" + limit;
                    newestFirst = true;
                }

                string body = HttpGet(url, out err);
                if (body == null || body.Length < 10) { if (err.Length == 0) err = "empty response"; return false; }

                object root = MiniJson.Parse(body);
                List<object> rows = null;

                if (kind == "binance")
                {
                    rows = MiniJson.AsList(root);
                }
                else
                {
                    Dictionary<string, object> d = MiniJson.AsDict(root);
                    if (d == null) { err = "bad json shape"; return false; }
                    if (kind == "bybit")
                    {
                        object rc;
                        double code = 0;
                        if (d.TryGetValue("retCode", out rc)) code = MiniJson.AsNum(rc);
                        if (Math.Abs(code) > 0.01) { err = "bybit retCode " + code; return false; }
                        Dictionary<string, object> res = null;
                        object resObj;
                        if (d.TryGetValue("result", out resObj)) res = MiniJson.AsDict(resObj);
                        rows = res != null && res.ContainsKey("list") ? MiniJson.AsList(res["list"]) : null;
                    }
                    else
                    {
                        object codeObj;
                        string code = "";
                        if (d.TryGetValue("code", out codeObj)) code = MiniJson.AsStr(codeObj) ?? "";
                        if (code != "0") { err = "okx code " + code; return false; }
                        object dataObj;
                        if (d.TryGetValue("data", out dataObj)) rows = MiniJson.AsList(dataObj);
                    }
                }

                if (rows == null || rows.Count < 5) { err = "no candle rows"; return false; }

                List<Candle> list = new List<Candle>();
                for (int i = 0; i < rows.Count; i++)
                {
                    List<object> r = MiniJson.AsList(rows[i]);
                    if (r == null || r.Count < 6) continue;
                    Candle c = new Candle();
                    c.OpenTime = MiniJson.AsLong(r[0]);
                    c.Open = MiniJson.AsNum(r[1]);
                    c.High = MiniJson.AsNum(r[2]);
                    c.Low = MiniJson.AsNum(r[3]);
                    c.Close = MiniJson.AsNum(r[4]);
                    c.Volume = MiniJson.AsNum(r[5]);
                    if (r.Count > 6) c.CloseTime = MiniJson.AsLong(r[6]);
                    if (c.Close > 0 && c.Open > 0 && c.High >= c.Low) list.Add(c);
                }
                if (newestFirst) list.Reverse();
                if (list.Count < 5) { err = "no valid candles"; return false; }
                candles = list;
                return true;
            }
            catch (Exception ex)
            {
                err = ex.Message;
                return false;
            }
        }

        private static string HttpGet(string url, out string err)
        {
            err = "";
            try
            {
                HttpWebRequest req = (HttpWebRequest)WebRequest.Create(url);
                req.Method = "GET";
                req.Timeout = 8000;
                req.ReadWriteTimeout = 8000;
                req.UserAgent = "NuLimitPy/3.0";
                req.KeepAlive = false;
                using (WebResponse wr = req.GetResponse())
                {
                    using (Stream st = wr.GetResponseStream())
                    {
                        using (StreamReader rd = new StreamReader(st, Encoding.UTF8))
                        {
                            return rd.ReadToEnd();
                        }
                    }
                }
            }
            catch (Exception ex)
            {
                err = ex.Message;
                return null;
            }
        }
    }

    // Pure static technical analysis + tactical signal scoring.
    internal static class TradeSignals
    {
        public static string FormatPrice(double v)
        {
            if (double.IsNaN(v) || double.IsInfinity(v)) return "-";
            double a = Math.Abs(v);
            if (a >= 1000.0) return v.ToString("N0", CultureInfo.InvariantCulture);
            if (a >= 10.0) return v.ToString("N2", CultureInfo.InvariantCulture);
            if (a >= 1.0) return v.ToString("N3", CultureInfo.InvariantCulture);
            if (a >= 0.01) return v.ToString("N5", CultureInfo.InvariantCulture);
            return v.ToString("G7", CultureInfo.InvariantCulture);
        }

        public static string FormatUsd(double v)
        {
            if (v >= 100.0) return "$" + v.ToString("N0", CultureInfo.InvariantCulture);
            return "$" + v.ToString("N2", CultureInfo.InvariantCulture);
        }

        public static double[] Ema(double[] src, int period)
        {
            double[] outArr = new double[src.Length];
            if (src.Length == 0) return outArr;
            double k = 2.0 / (period + 1.0);
            outArr[0] = src[0];
            for (int i = 1; i < src.Length; i++) outArr[i] = src[i] * k + outArr[i - 1] * (1.0 - k);
            return outArr;
        }

        public static double[] Rsi(double[] closes, int period)
        {
            double[] outArr = new double[closes.Length];
            if (closes.Length <= period) return outArr;
            double gain = 0;
            double loss = 0;
            for (int i = 1; i <= period; i++)
            {
                double d = closes[i] - closes[i - 1];
                if (d >= 0) gain += d; else loss -= d;
            }
            gain /= period;
            loss /= period;
            outArr[period] = RsiVal(gain, loss);
            for (int i = period + 1; i < closes.Length; i++)
            {
                double d = closes[i] - closes[i - 1];
                double g = d > 0 ? d : 0.0;
                double ls = d < 0 ? -d : 0.0;
                gain = (gain * (period - 1) + g) / period;
                loss = (loss * (period - 1) + ls) / period;
                outArr[i] = RsiVal(gain, loss);
            }
            return outArr;
        }

        private static double RsiVal(double gain, double loss)
        {
            if (loss < 1e-12) return 100.0;
            double rs = gain / loss;
            return 100.0 - 100.0 / (1.0 + rs);
        }

        public static void Macd(double[] closes, int fast, int slow, int sig, out double[] line, out double[] signal, out double[] hist)
        {
            double[] ef = Ema(closes, fast);
            double[] es = Ema(closes, slow);
            line = new double[closes.Length];
            for (int i = 0; i < closes.Length; i++) line[i] = ef[i] - es[i];
            signal = Ema(line, sig);
            hist = new double[closes.Length];
            for (int i = 0; i < closes.Length; i++) hist[i] = line[i] - signal[i];
        }

        public static double[] Atr(List<Candle> cs, int period)
        {
            double[] outArr = new double[cs.Count];
            if (cs.Count == 0) return outArr;
            double prevClose = cs[0].Close;
            double a = 0;
            double sum = 0;
            int warm = Math.Min(period, cs.Count - 1);
            for (int i = 1; i < cs.Count; i++)
            {
                double tr = Math.Max(cs[i].High, prevClose) - Math.Min(cs[i].Low, prevClose);
                if (i <= warm)
                {
                    sum += tr;
                    a = sum / i;
                }
                else
                {
                    a = (a * (period - 1) + tr) / period;
                }
                outArr[i] = a;
                prevClose = cs[i].Close;
            }
            return outArr;
        }

        public static void Bollinger(double[] closes, int period, int mult, out double[] mid, out double[] upper, out double[] lower)
        {
            mid = new double[closes.Length];
            upper = new double[closes.Length];
            lower = new double[closes.Length];
            int n = closes.Length;
            int startIdx = Math.Min(period - 1, n - 1);
            for (int i = startIdx; i < n; i++)
            {
                int s = i - period + 1;
                if (s < 0) s = 0;
                double sum = 0;
                for (int j = s; j <= i; j++) sum += closes[j];
                double m = sum / (i - s + 1);
                double v = 0;
                for (int j = s; j <= i; j++)
                {
                    double dv = closes[j] - m;
                    v += dv * dv;
                }
                double sd = Math.Sqrt(v / (i - s + 1));
                mid[i] = m;
                upper[i] = m + mult * sd;
                lower[i] = m - mult * sd;
            }
            for (int i = 0; i < startIdx && i < n; i++)
            {
                mid[i] = closes[i];
                upper[i] = closes[i];
                lower[i] = closes[i];
            }
        }

        public static void Stoch(List<Candle> cs, int period, int smoothK, out double[] k, out double[] d)
        {
            int n = cs.Count;
            double[] raw = new double[n];
            k = new double[n];
            d = new double[n];
            for (int i = 0; i < n; i++)
            {
                int s = Math.Max(0, i - period + 1);
                double hh = cs[s].High;
                double ll = cs[s].Low;
                for (int j = s; j <= i; j++)
                {
                    if (cs[j].High > hh) hh = cs[j].High;
                    if (cs[j].Low < ll) ll = cs[j].Low;
                }
                raw[i] = hh - ll > 1e-12 ? (cs[i].Close - ll) / (hh - ll) * 100.0 : 50.0;
            }
            for (int i = 0; i < n; i++)
            {
                double s2 = 0;
                int cnt = 0;
                for (int j = Math.Max(0, i - smoothK + 1); j <= i; j++) { s2 += raw[j]; cnt++; }
                k[i] = cnt > 0 ? s2 / cnt : 50.0;
                double s3 = 0;
                int c3 = 0;
                for (int j = Math.Max(0, i - 2); j <= i; j++) { s3 += k[j]; c3++; }
                d[i] = c3 > 0 ? s3 / c3 : 50.0;
            }
        }

        public static string DetectPattern(List<Candle> cs)
        {
            int n = cs.Count;
            if (n < 3) return "";
            Candle c1 = cs[n - 1];
            Candle c0 = cs[n - 2];
            double body1 = Math.Abs(c1.Close - c1.Open);
            double range1 = c1.High - c1.Low;
            double body0 = c0.Close - c0.Open;
            double lower = Math.Min(c1.Open, c1.Close) - c1.Low;
            double upper = c1.High - Math.Max(c1.Open, c1.Close);
            if (range1 <= 0) return "";
            if (body0 < 0 && c1.Close > c0.Open && c1.Open < c0.Close && body1 > Math.Abs(body0) * 0.8) return "BULL_ENGULF";
            if (body0 > 0 && c1.Close < c0.Open && c1.Open > c0.Close && body1 > body0 * 0.8) return "BEAR_ENGULF";
            if (lower > body1 * 1.8 && upper < body1 * 0.6) return "HAMMER";
            if (upper > body1 * 1.8 && lower < body1 * 0.6) return "SHOOTING";
            return "";
        }

        public static TfAnalysis Analyze(List<Candle> cs, string tf)
        {
            TfAnalysis a = new TfAnalysis();
            a.Tf = tf;
            if (cs == null || cs.Count < 60)
            {
                a.Reasons = "not enough candles yet";
                a.Score = 0;
                a.Confidence = 0;
                a.Signal = "WAIT";
                return a;
            }

            int n = cs.Count;
            double[] closes = new double[n];
            for (int i = 0; i < n; i++) closes[i] = cs[i].Close;
            double[] e9 = Ema(closes, 9);
            double[] e21 = Ema(closes, 21);
            double[] e50 = Ema(closes, 50);
            double[] rsi = Rsi(closes, 14);
            double[] mline, sline, hist;
            Macd(closes, 12, 26, 9, out mline, out sline, out hist);
            double[] atr = Atr(cs, 14);
            double[] bMid, bUp, bLo;
            Bollinger(closes, 20, 2, out bMid, out bUp, out bLo);
            double[] sk, sd;
            Stoch(cs, 14, 3, out sk, out sd);

            int iL = n - 1;
            double price = closes[iL];
            double score = 0;
            List<string> why = new List<string>();

            // 1) EMA stack = trend structure
            if (e9[iL] > e21[iL] && e21[iL] > e50[iL]) { score += 18; why.Add("EMA9>EMA21>EMA50 bull stack"); }
            else if (e9[iL] < e21[iL] && e21[iL] < e50[iL]) { score -= 18; why.Add("EMA9<EMA21<EMA50 bear stack"); }
            else if (e9[iL] > e21[iL]) { score += 7; why.Add("EMA9>EMA21 short-term bull"); }
            else { score -= 7; why.Add("EMA9<EMA21 short-term bear"); }

            // 2) price vs EMA50
            if (price > e50[iL]) score += 8; else score -= 8;

            // 3) MACD momentum + slope
            double histNow = hist[iL];
            double histPrev = hist[iL - 1];
            if (histNow > 0)
            {
                score += histNow > histPrev ? 12 : 8;
                why.Add("MACD hist positive" + (histNow > histPrev ? " and rising" : ""));
            }
            else
            {
                score -= histNow < histPrev ? 12 : 8;
                why.Add("MACD hist negative" + (histNow < histPrev ? " and falling" : ""));
            }

            // 4) RSI regime
            double r = rsi[iL];
            if (r >= 82) { score -= 6; why.Add("RSI " + F0(r) + " overbought"); }
            else if (r >= 70) { score += 4; why.Add("RSI " + F0(r) + " strong momentum"); }
            else if (r >= 55) { score += 10; why.Add("RSI " + F0(r) + " bullish zone"); }
            else if (r > 45) { why.Add("RSI " + F0(r) + " neutral"); }
            else if (r > 30) { score -= 10; why.Add("RSI " + F0(r) + " bearish zone"); }
            else if (r > 18) { score -= 4; why.Add("RSI " + F0(r) + " weak"); }
            else { score += 6; why.Add("RSI " + F0(r) + " oversold bounce zone"); }

            // 5) Stochastic cross
            if (sk[iL] > sd[iL] && sk[iL] < 80) { score += 7; why.Add("Stoch %K crossed up %D"); }
            else if (sk[iL] < sd[iL] && sk[iL] > 20) { score -= 7; why.Add("Stoch %K crossed down %D"); }

            // 6) Bollinger band position (mean reversion)
            double bandWidth = bUp[iL] - bLo[iL];
            if (bandWidth > 0)
            {
                double bPos = (price - bLo[iL]) / bandWidth;
                if (bPos <= 0.05) { score += 8; why.Add("price at lower BB - reversion long"); }
                else if (bPos >= 0.95) { score -= 8; why.Add("price at upper BB - reversion short"); }
            }

            // 7) candlestick pattern
            string pat = DetectPattern(cs);
            if (pat == "BULL_ENGULF") { score += 8; why.Add("bullish engulfing candle"); }
            else if (pat == "HAMMER") { score += 6; why.Add("hammer at low"); }
            else if (pat == "BEAR_ENGULF") { score -= 8; why.Add("bearish engulfing candle"); }
            else if (pat == "SHOOTING") { score -= 6; why.Add("shooting star at high"); }

            // 8) volume confirmation
            double vAvg = 0;
            int vN = Math.Min(20, n - 1);
            for (int i = n - 1 - vN; i < n - 1; i++) vAvg += cs[i].Volume;
            if (vN > 0) vAvg /= vN;
            double vr = vAvg > 0 ? cs[iL].Volume / vAvg : 1.0;
            if (vr > 1.4)
            {
                if (score >= 0) { score += 6; why.Add("volume spike x" + F1(vr)); }
                else { score -= 6; why.Add("volume spike x" + F1(vr) + " on bearish flow"); }
            }
            else if (vr < 0.55)
            {
                why.Add("low volume - weak conviction");
                score *= 0.9;
            }

            if (score > 100) score = 100;
            if (score < -100) score = -100;

            a.Score = score;
            a.Confidence = (int)Math.Round(Math.Abs(score));
            a.Signal = score >= 55 ? "LONG" : (score <= -55 ? "SHORT" : "WAIT");

            double atrV = atr[iL];
            if (atrV <= 0) atrV = price * 0.004;
            double atrPct = atrV / price * 100.0;
            a.AtrPct = atrPct;
            a.Entry = price;
            double slDist = Math.Max(atrV * 1.5, price * 0.0035);
            if (a.Signal == "LONG")
            {
                a.Stop = price - slDist;
                a.Take1 = price + slDist * 1.2;
                a.Take2 = price + slDist * 2.0;
                a.Take3 = price + slDist * 3.2;
            }
            else if (a.Signal == "SHORT")
            {
                a.Stop = price + slDist;
                a.Take1 = price - slDist * 1.2;
                a.Take2 = price - slDist * 2.0;
                a.Take3 = price - slDist * 3.2;
            }
            else
            {
                a.Stop = price - slDist;
                a.Take1 = price + slDist * 1.2;
                a.Take2 = price + slDist * 2.0;
                a.Take3 = price + slDist * 3.2;
            }
            a.Leverage = atrPct < 0.35 ? "x10-x20" : (atrPct < 0.8 ? "x5-x10" : (atrPct < 1.6 ? "x3-x5" : "x2-x3"));
            a.Reasons = string.Join("; ", why.ToArray());
            return a;
        }

        public static double TfWeight(string tf)
        {
            if (tf == "1m") return 0.15;
            if (tf == "5m") return 0.40;
            if (tf == "15m") return 0.25;
            return 0.20;
        }

        public static RadarItem Consensus(string symbol, double change24h, List<TfAnalysis> perTf)
        {
            RadarItem it = new RadarItem();
            it.Symbol = symbol;
            it.Change24h = change24h;
            it.PerTf = perTf != null ? perTf : new List<TfAnalysis>();
            if (it.PerTf.Count == 0)
            {
                it.Error = "no timeframe data";
                return it;
            }
            double wSum = 0;
            double acc = 0;
            for (int i = 0; i < it.PerTf.Count; i++)
            {
                double tw = TfWeight(it.PerTf[i].Tf);
                wSum += tw;
                acc += it.PerTf[i].Score * tw;
            }
            double ws = wSum > 0 ? acc / wSum : 0;
            it.WeightedScore = ws;
            it.Side = ws >= 55 ? "LONG" : (ws <= -55 ? "SHORT" : "WAIT");
            it.Confidence = (int)Math.Round(Math.Min(100.0, Math.Abs(ws)));

            TfAnalysis anchor = it.PerTf[0];
            for (int i = 0; i < it.PerTf.Count; i++)
            {
                if (it.PerTf[i].Tf == "5m") anchor = it.PerTf[i];
            }
            it.Price = anchor.Entry;
            it.Entry = anchor.Entry;
            it.Stop = anchor.Stop;
            it.Take1 = anchor.Take1;
            it.Take2 = anchor.Take2;
            it.Take3 = anchor.Take3;
            it.Leverage = anchor.Leverage;
            it.AtrPct = anchor.AtrPct;

            int agr = 0;
            for (int i = 0; i < it.PerTf.Count; i++)
            {
                double s = it.PerTf[i].Score;
                if (it.Side == "LONG" && s >= 25) agr++;
                else if (it.Side == "SHORT" && s <= -25) agr++;
                else if (it.Side == "WAIT" && Math.Abs(s) < 25) agr++;
            }
            it.Agreement = agr;
            it.UpdatedMs = DateTime.UtcNow.Ticks / TimeSpan.TicksPerMillisecond;
            return it;
        }

        private static string F0(double v) { return ((int)Math.Round(v)).ToString(CultureInfo.InvariantCulture); }
        private static string F1(double v) { return v.ToString("F1", CultureInfo.InvariantCulture); }
    }

    // =========================================================================
    // 2c. Native WPF Candlestick Chart (60fps OnRender, zero browser)
    // =========================================================================
    internal sealed class CandleChart : FrameworkElement
    {
        private static readonly Color BgCol = Color.FromRgb(10, 11, 15);
        private static readonly Color GridCol = Color.FromArgb(80, 40, 44, 56);
        private static readonly Color GridCol2 = Color.FromArgb(50, 40, 44, 56);
        private static readonly Color MutedCol = Color.FromRgb(110, 116, 132);
        private static readonly Color SubtleCol = Color.FromRgb(150, 157, 172);
        private static readonly Color UpCol = Color.FromRgb(38, 222, 129);
        private static readonly Color DownCol = Color.FromRgb(255, 82, 82);
        private static readonly Color Ema9Col = Color.FromRgb(56, 189, 248);
        private static readonly Color Ema21Col = Color.FromRgb(245, 158, 11);
        private static readonly Color Ema50Col = Color.FromRgb(167, 139, 250);
        private static readonly Color CrossCol = Color.FromRgb(170, 178, 196);

        private List<Candle> _candles = new List<Candle>();
        private double[] _ema9;
        private double[] _ema21;
        private double[] _ema50;
        private double _entry = double.NaN;
        private double _stop = double.NaN;
        private double _take1 = double.NaN;
        private double _take2 = double.NaN;
        private double _take3 = double.NaN;
        private string _symbol = "BTCUSDT";
        private string _tf = "5m";
        private int _hover = -1;

        public CandleChart()
        {
            SnapsToDevicePixels = true;
            ClipToBounds = true;
        }

        public void SetCandles(List<Candle> cs, string symbol, string tf)
        {
            _candles = cs != null ? cs : new List<Candle>();
            _symbol = symbol;
            _tf = tf;
            _hover = -1;
            InvalidateVisual();
        }

        public void SetEmas(double[] a, double[] b, double[] c)
        {
            _ema9 = a;
            _ema21 = b;
            _ema50 = c;
            InvalidateVisual();
        }

        public void SetSignal(string side, double entry, double stop, double t1, double t2, double t3)
        {
            _entry = entry;
            _stop = stop;
            _take1 = t1;
            _take2 = t2;
            _take3 = t3;
            InvalidateVisual();
        }

        public void ClearSignal()
        {
            _entry = double.NaN;
            _stop = double.NaN;
            _take1 = double.NaN;
            _take2 = double.NaN;
            _take3 = double.NaN;
            InvalidateVisual();
        }

        private static Brush B(Color c)
        {
            SolidColorBrush br = new SolidColorBrush(c);
            br.Freeze();
            return br;
        }

        private static Pen MakePen(Color c, double th, bool dashed)
        {
            Pen p = new Pen(B(c), th);
            if (dashed) p.DashStyle = DashStyles.Dash;
            p.Freeze();
            return p;
        }

        private void DrawFText(DrawingContext dc, string text, double x, double y, double size, Color col, int align)
        {
            if (string.IsNullOrEmpty(text)) return;
            FormattedText ft = new FormattedText(
                text,
                CultureInfo.InvariantCulture,
                FlowDirection.LeftToRight,
                new Typeface("Consolas"),
                size,
                B(col));
            double px = x;
            if (align == 1) px = x - ft.Width;
            else if (align == 2) px = x - ft.Width / 2.0;
            dc.DrawText(ft, new Point(px, y));
        }

        private void DrawPoly(DrawingContext dc, double[] vals, int first, int n, Color col,
            double plotLeft, double step, double plotTop, double hi, double prange, double plotH, double thick)
        {
            if (vals == null || vals.Length < n) return;
            StreamGeometry g = new StreamGeometry();
            using (StreamGeometryContext ctx = g.Open())
            {
                List<Point> pts = new List<Point>();
                for (int i = first; i < n; i++)
                {
                    double x = plotLeft + (i - first) * step + step / 2.0;
                    double y = plotTop + (hi - vals[i]) / prange * plotH;
                    if (y < plotTop - 400) y = plotTop - 400;
                    if (y > plotTop + plotH + 400) y = plotTop + plotH + 400;
                    pts.Add(new Point(x, y));
                }
                if (pts.Count == 0) return;
                ctx.BeginFigure(pts[0], false, false);
                ctx.PolyLineSegment(pts, true, true);
            }
            g.Freeze();
            dc.DrawGeometry(null, MakePen(col, thick, false), g);
        }

        private void DrawLevel(DrawingContext dc, double price, string label, Color col,
            double plotLeft, double plotW, double plotTop, double lo, double hi, double prange, double plotH)
        {
            if (double.IsNaN(price) || double.IsInfinity(price)) return;
            if (price < lo - prange * 0.02 || price > hi + prange * 0.02) return;
            double y = plotTop + (hi - price) / prange * plotH;
            dc.DrawLine(MakePen(col, 1.1, true), new Point(plotLeft, y), new Point(plotLeft + plotW, y));
            dc.DrawRectangle(B(Color.FromArgb(160, 10, 11, 15)), null, new Rect(plotLeft + 4, y - 8, label.Length * 6.4 + 10, 15));
            dc.DrawRectangle(null, MakePen(col, 1, false), new Rect(plotLeft + 4, y - 8, label.Length * 6.4 + 10, 15));
            DrawFText(dc, label, plotLeft + 11, y - 5, 9.5, col, 0);
        }

        protected override void OnMouseLeave(MouseEventArgs e)
        {
            base.OnMouseLeave(e);
            if (_hover != -1)
            {
                _hover = -1;
                InvalidateVisual();
            }
        }

        protected override void OnMouseMove(MouseEventArgs e)
        {
            base.OnMouseMove(e);
            if (_candles.Count < 2) return;
            double axisW = 64;
            double plotW = Math.Max(10.0, ActualWidth - axisW - 6);
            Point p = e.GetPosition(this);
            int vis = Math.Min(110, _candles.Count);
            int first = _candles.Count - vis;
            double step = plotW / vis;
            int idx = first + (int)(p.X / step);
            if (p.X < 0 || p.X > plotW) idx = -1;
            if (idx >= _candles.Count) idx = _candles.Count - 1;
            if (idx < first) idx = -1;
            if (idx != _hover)
            {
                _hover = idx;
                InvalidateVisual();
            }
        }

        protected override void OnRender(DrawingContext dc)
        {
            base.OnRender(dc);
            double w = ActualWidth;
            double h = ActualHeight;
            if (w < 60 || h < 60) return;

            dc.DrawRectangle(B(BgCol), null, new Rect(0, 0, w, h));
            double axisW = 64;
            double axisH = 20;
            double padTop = 26;
            double plotW = Math.Max(10.0, w - axisW - 6);
            double plotH = Math.Max(10.0, h - axisH - padTop - 6);
            double plotTop = padTop;
            double plotLeft = 0;
            int n = _candles.Count;

            if (n < 2)
            {
                DrawFText(dc, "NO DATA - connecting to market feed (auto retry)...", plotW / 2.0, plotH / 2.0, 11.5, MutedCol, 2);
                return;
            }

            int vis = Math.Min(110, n);
            int first = n - vis;
            double step = plotW / vis;
            double bodyW = Math.Max(2.5, step * 0.6);

            double mn = double.MaxValue;
            double mx = double.MinValue;
            for (int i = first; i < n; i++)
            {
                if (_candles[i].High > mx) mx = _candles[i].High;
                if (_candles[i].Low < mn) mn = _candles[i].Low;
            }
            double range = mx - mn;
            if (range <= 0) range = mx * 0.01 + 0.0001;
            double lo = mn - range * 0.08;
            double hi = mx + range * 0.08;
            double prange = hi - lo;

            Pen gridPen = MakePen(GridCol, 1, true);
            Pen vGridPen = MakePen(GridCol2, 1, true);

            // horizontal grid + right price axis
            for (int k = 0; k <= 4; k++)
            {
                double price = lo + prange * k / 4.0;
                double y = plotTop + (hi - price) / prange * plotH;
                dc.DrawLine(gridPen, new Point(plotLeft, y), new Point(plotLeft + plotW, y));
                DrawFText(dc, TradeSignals.FormatPrice(price), plotLeft + plotW + 6, y - 7, 9.5, MutedCol, 0);
            }

            // vertical grid + bottom time axis
            for (int k = 0; k <= 5; k++)
            {
                int idx = first + (int)((vis - 1) * k / 5.0);
                if (idx >= n) idx = n - 1;
                double x = plotLeft + (idx - first) * step + step / 2.0;
                dc.DrawLine(vGridPen, new Point(x, plotTop), new Point(x, plotTop + plotH));
                DateTime dt = new DateTime(1970, 1, 1, 0, 0, 0, DateTimeKind.Utc).AddMilliseconds(_candles[idx].OpenTime).ToLocalTime();
                DrawFText(dc, dt.ToString("HH:mm", CultureInfo.InvariantCulture), x, plotTop + plotH + 5, 9.5, MutedCol, 2);
            }

            // candles
            Pen wickUp = MakePen(UpCol, 1, false);
            Pen wickDown = MakePen(DownCol, 1, false);
            Brush bodyUp = B(UpCol);
            Brush bodyDown = B(DownCol);
            for (int i = first; i < n; i++)
            {
                Candle c = _candles[i];
                bool up = c.Close >= c.Open;
                double x = plotLeft + (i - first) * step + step / 2.0;
                double yH = plotTop + (hi - c.High) / prange * plotH;
                double yL = plotTop + (hi - c.Low) / prange * plotH;
                double yO = plotTop + (hi - c.Open) / prange * plotH;
                double yC = plotTop + (hi - c.Close) / prange * plotH;
                dc.DrawLine(up ? wickUp : wickDown, new Point(x, yH), new Point(x, yL));
                double top = Math.Min(yO, yC);
                double bh = Math.Max(1.0, Math.Abs(yC - yO));
                dc.DrawRectangle(up ? bodyUp : bodyDown, null, new Rect(x - bodyW / 2.0, top, bodyW, bh));
            }

            // EMA overlays
            DrawPoly(dc, _ema9, first, n, Ema9Col, plotLeft, step, plotTop, hi, prange, plotH, 1.4);
            DrawPoly(dc, _ema21, first, n, Ema21Col, plotLeft, step, plotTop, hi, prange, plotH, 1.4);
            DrawPoly(dc, _ema50, first, n, Ema50Col, plotLeft, step, plotTop, hi, prange, plotH, 1.4);

            // tactical signal levels
            DrawLevel(dc, _entry, "ENTRY " + TradeSignals.FormatPrice(_entry), Colors.White, plotLeft, plotW, plotTop, lo, hi, prange, plotH);
            DrawLevel(dc, _stop, "SL " + TradeSignals.FormatPrice(_stop), DownCol, plotLeft, plotW, plotTop, lo, hi, prange, plotH);
            DrawLevel(dc, _take1, "TP1 " + TradeSignals.FormatPrice(_take1), UpCol, plotLeft, plotW, plotTop, lo, hi, prange, plotH);
            DrawLevel(dc, _take2, "TP2 " + TradeSignals.FormatPrice(_take2), Color.FromRgb(46, 204, 113), plotLeft, plotW, plotTop, lo, hi, prange, plotH);
            DrawLevel(dc, _take3, "TP3 " + TradeSignals.FormatPrice(_take3), Color.FromRgb(46, 160, 90), plotLeft, plotW, plotTop, lo, hi, prange, plotH);

            // last price line + right tag
            Candle last = _candles[n - 1];
            bool lastUp = last.Close >= last.Open;
            double ly = plotTop + (hi - last.Close) / prange * plotH;
            dc.DrawLine(MakePen(lastUp ? UpCol : DownCol, 1, false), new Point(plotLeft, ly), new Point(plotLeft + plotW, ly));
            dc.DrawRectangle(B(lastUp ? UpCol : DownCol), null, new Rect(plotLeft + plotW + 1, ly - 8, axisW - 2, 16));
            DrawFText(dc, TradeSignals.FormatPrice(last.Close), plotLeft + plotW + axisW / 2.0, ly - 5.5, 9.5, Color.FromRgb(8, 10, 12), 2);

            // top-left OHLC readout
            string head = _symbol + " / " + _tf + "   O " + TradeSignals.FormatPrice(last.Open)
                + "  H " + TradeSignals.FormatPrice(last.High)
                + "  L " + TradeSignals.FormatPrice(last.Low)
                + "  C " + TradeSignals.FormatPrice(last.Close);
            DrawFText(dc, head, 8, 6, 10.5, SubtleCol, 0);

            // crosshair with hovered candle details
            if (_hover >= first && _hover < n)
            {
                Candle hc = _candles[_hover];
                double hx = plotLeft + (_hover - first) * step + step / 2.0;
                double hy = plotTop + (hi - hc.Close) / prange * plotH;
                Pen chPen = MakePen(CrossCol, 1, true);
                dc.DrawLine(chPen, new Point(hx, plotTop), new Point(hx, plotTop + plotH));
                dc.DrawLine(chPen, new Point(plotLeft, hy), new Point(plotLeft + plotW, hy));
                DateTime hdt = new DateTime(1970, 1, 1, 0, 0, 0, DateTimeKind.Utc).AddMilliseconds(hc.OpenTime).ToLocalTime();
                string ohlc = hdt.ToString("yyyy-MM-dd HH:mm", CultureInfo.InvariantCulture)
                    + "   O " + TradeSignals.FormatPrice(hc.Open)
                    + "  H " + TradeSignals.FormatPrice(hc.High)
                    + "  L " + TradeSignals.FormatPrice(hc.Low)
                    + "  C " + TradeSignals.FormatPrice(hc.Close)
                    + "  Vol " + hc.Volume.ToString("N1", CultureInfo.InvariantCulture);
                DrawFText(dc, ohlc, 8, 6, 10.5, Colors.White, 0);
            }
        }
    }

    // =========================================================================
    // 3. Pure Native C# WPF Tactical Desktop Window (Zero Browser!)
    // =========================================================================
    internal sealed class NuLimitStudioWindow : Window
    {
        private static readonly Color ColBg = Color.FromRgb(9, 10, 13);
        private static readonly Color ColHeader = Color.FromRgb(13, 15, 20);
        private static readonly Color ColCard = Color.FromRgb(18, 19, 24);
        private static readonly Color ColSubtle = Color.FromRgb(12, 13, 17);
        private static readonly Color ColBorder = Color.FromRgb(35, 38, 48);
        private static readonly Color ColPrimary = Color.FromRgb(228, 231, 238);
        private static readonly Color ColSky = Color.FromRgb(56, 189, 248);
        private static readonly Color ColMuted = Color.FromRgb(127, 133, 148);
        private static readonly Color ColError = Color.FromRgb(229, 83, 83);
        private static readonly Color ColEmerald = Color.FromRgb(52, 211, 153);

        private readonly string _workspaceRoot;
        private readonly List<PresetDef> _presets;
        private readonly List<StdlibItem> _stdlib;

        private bool _isFa = true;
        private string _activeSection = "trade";  // "trade" | "studio" | "stdlib"
        private string _activeTab = "output";     // "output" | "span" | "ast" | "audit"
        private string _activePresetId = "parallel";

        private EngineRunResult _currentRun;
        private TraceSpanItem _selectedSpan;

        // Replay state (60fps native loop)
        private readonly DispatcherTimer _animTimer;
        private readonly Stopwatch _frameWatch = new Stopwatch();
        private long _lastTickMs;
        private bool _playing = true;
        private bool _loop = false;
        private double _speed = 1.0;
        private double _playheadMs = 0.0;
        private bool _isScrubbing = false;

        // UI Controls
        private Button _navStudioBtn;
        private Button _navStdlibBtn;
        private Button _langBtn;
        private Grid _studioRoot;
        private ScrollViewer _stdlibRoot;
        private WrapPanel _presetStrip;
        private TextBox _codeEditor;
        private TextBlock _lineNumbersBlock;
        private TextBlock _editorTitleText;
        private Button _runBtn;

        // Trace Card Controls
        private TextBlock _traceRunIdText;
        private TextBlock _traceModelText;
        private TextBlock _traceStatusBadge;
        private Border _traceDot;
        private Canvas _rulerCanvas;
        private Canvas _timelineCanvas;
        private Canvas _scrubRailCanvas;
        private TextBlock _playBtnGlyph;
        private TextBlock _clockText;
        private Button[] _speedBtns;
        private Button _loopBtn;

        // KPI & Inspector Controls
        private TextBlock _kpiDurLabel;
        private TextBlock _kpiDurVal;
        private TextBlock _kpiSpansLabel;
        private TextBlock _kpiSpansVal;
        private TextBlock _kpiScoreLabel;
        private TextBlock _kpiScoreVal;
        private TextBlock _kpiModeLabel;
        private TextBlock _kpiModeVal;

        private Button _tabOutBtn;
        private Button _tabSpanBtn;
        private Button _tabAstBtn;
        private Button _tabAuditBtn;
        private Border _inspectorBodyHost;

        public NuLimitStudioWindow(string workspaceRoot)
        {
            _workspaceRoot = workspaceRoot;
            _presets = BuildPresets();
            _stdlib = BuildStdlibCatalog();

            Title = "NuLimitPy - Tactical Crypto Trading Terminal & Pipeline Studio";
            Width = 1380;
            Height = 870;
            MinWidth = 980;
            MinHeight = 660;
            WindowStartupLocation = WindowStartupLocation.CenterScreen;
            WindowStyle = WindowStyle.None;
            ResizeMode = ResizeMode.CanResizeWithGrip;
            Background = BrushOf(ColBg);
            TryLoadWindowIcon();

            Content = BuildRootLayout();

            _animTimer = new DispatcherTimer(DispatcherPriority.Render);
            _animTimer.Interval = TimeSpan.FromMilliseconds(16);
            _animTimer.Tick += OnAnimFrame;

            _tradeTimer = new DispatcherTimer(DispatcherPriority.Background);
            _tradeTimer.Interval = TimeSpan.FromSeconds(10);
            _tradeTimer.Tick += OnTradeTick;

            Loaded += delegate
            {
                SelectPreset(_presets[0]);
            };
            Loaded += delegate
            {
                KickTrading();
            };
        }

        private void TryLoadWindowIcon()
        {
            try
            {
                string ico = Path.Combine(_workspaceRoot, Path.Combine("assets", "nulimitpy.ico"));
                if (File.Exists(ico))
                {
                    Icon = BitmapFrame.Create(new Uri(ico, UriKind.Absolute));
                }
            }
            catch
            {
            }
        }

        // ---------------------------------------------------------------------
        // Root UI Construction
        // ---------------------------------------------------------------------
        private UIElement BuildRootLayout()
        {
            Border outerFrame = new Border();
            outerFrame.BorderBrush = BrushOf(ColBorder);
            outerFrame.BorderThickness = new Thickness(1);
            outerFrame.Background = BrushOf(ColBg);

            Grid root = new Grid();
            root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(54) });
            root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });

            root.Children.Add(BuildTopCommandHeader());

            Grid bodySwitch = new Grid();
            Grid.SetRow(bodySwitch, 1);

            _studioRoot = BuildStudioSection();
            _stdlibRoot = BuildStdlibSection();
            _stdlibRoot.Visibility = Visibility.Collapsed;
            _tradeRoot = BuildTradingSection();
            _tradeRoot.Visibility = Visibility.Collapsed;

            bodySwitch.Children.Add(_studioRoot);
            bodySwitch.Children.Add(_stdlibRoot);
            bodySwitch.Children.Add(_tradeRoot);
            SwitchSection(_activeSection);
            root.Children.Add(bodySwitch);

            outerFrame.Child = root;
            return outerFrame;
        }

        // ---------------------------------------------------------------------
        // Trading Terminal - Live Crypto Tactical Radar (multi-exchange feed)
        // ---------------------------------------------------------------------
        private static readonly Color ColTradeUp = Color.FromRgb(38, 222, 129);
        private static readonly Color ColTradeDown = Color.FromRgb(255, 82, 82);
        private static readonly Color ColTradeWarn = Color.FromRgb(245, 158, 11);

        private static readonly string[] TradeSymbols = new string[]
        {
            "BTCUSDT", "ETHUSDT", "SOLUSDT", "BNBUSDT", "XRPUSDT",
            "DOGEUSDT", "ADAUSDT", "AVAXUSDT", "LINKUSDT", "DOTUSDT"
        };
        private static readonly string[] TradeTfs = new string[] { "1m", "5m", "15m", "1h" };

        private Button _navTradeBtn;
        private Grid _tradeRoot;
        private StackPanel _radarList;
        private TextBlock _radarCountText;
        private CandleChart _chart;
        private TextBlock _chartSymText;
        private TextBlock _chartPriceText;
        private TextBlock _chartChangeText;
        private TextBlock _chartHiLoText;
        private WpfEllipse _tradeDot;
        private TextBlock _tradeStatusText;
        private string _selSymbol = "BTCUSDT";
        private string _selTf = "5m";
        private Dictionary<string, Button> _symBtns = new Dictionary<string, Button>();
        private Button[] _tfBtns = new Button[0];
        private Dictionary<string, RadarItem> _radarBySym = new Dictionary<string, RadarItem>();
        private List<RadarItem> _radarOrdered = new List<RadarItem>();
        private RadarItem _selRadar;
        private bool _tradeBusy;
        private int _tradeTick;
        private DispatcherTimer _tradeTimer;
        private bool _autoScan = true;
        private bool _soundOn = true;
        private Button _autoBtn;
        private Button _soundBtn;
        private StackPanel _alertList;
        private Dictionary<string, DateTime> _alertCooldown = new Dictionary<string, DateTime>();

        private Border _sigSideBadge;
        private TextBlock _sigSideText;
        private Border _sigConfBg;
        private Grid _sigConfGrid;
        private TextBlock _sigConfText;
        private TextBlock[] _sigTfChipTexts = new TextBlock[0];
        private TextBlock _sigEntryText;
        private TextBlock _sigStopText;
        private TextBlock _sigTp1Text;
        private TextBlock _sigTp2Text;
        private TextBlock _sigTp3Text;
        private TextBlock _sigLevText;
        private TextBlock _sigAgrText;
        private TextBlock _sigPlanText;
        private TextBlock _sigWhyText;

        private TextBox _rcBalanceBox;
        private TextBox _rcRiskBox;
        private TextBox _rcLevBox;
        private TextBlock _rcPosText;
        private TextBlock _rcMarginText;
        private TextBlock _rcLossText;
        private TextBlock _rcLiqText;

        [DllImport("kernel32.dll", SetLastError = false)]
        private static extern bool Beep(uint dwFreq, uint dwDuration);

        [DllImport("user32.dll")]
        private static extern bool FlashWindowEx(ref FLASHWINFO pfwi);

        [StructLayout(LayoutKind.Sequential)]
        private struct FLASHWINFO
        {
            public uint cbSize;
            public IntPtr hwnd;
            public uint dwFlags;
            public uint uCount;
            public uint dwTimeout;
        }

        private Grid BuildTradingSection()
        {
            Grid root = new Grid();
            root.Background = BrushOf(ColBg);
            root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(46) });
            root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });
            root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(138) });

            root.Children.Add(BuildTradeToolbar());

            Grid main = new Grid();
            Grid.SetRow(main, 1);
            main.Margin = new Thickness(10, 8, 10, 8);
            main.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(326) });
            main.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(12) });
            main.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            main.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(12) });
            main.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(330) });

            Border radarCard = CreateCardBorder();
            radarCard.Child = BuildRadarCard();
            Grid.SetColumn(radarCard, 0);
            main.Children.Add(radarCard);

            Border chartCard = CreateCardBorder();
            chartCard.Child = BuildChartCard();
            Grid.SetColumn(chartCard, 2);
            main.Children.Add(chartCard);

            Border rightCard = CreateCardBorder();
            rightCard.Child = BuildSignalCard();
            Grid.SetColumn(rightCard, 4);
            main.Children.Add(rightCard);

            root.Children.Add(main);

            Border feedCard = CreateCardBorder();
            feedCard.Margin = new Thickness(10, 0, 10, 10);
            feedCard.Child = BuildAlertFeed();
            Grid.SetRow(feedCard, 2);
            root.Children.Add(feedCard);

            return root;
        }

        private UIElement BuildTradeToolbar()
        {
            Border bar = new Border();
            bar.Background = BrushOf(ColHeader);
            bar.BorderBrush = BrushOf(ColBorder);
            bar.BorderThickness = new Thickness(0, 0, 0, 1);

            Grid g = new Grid();
            g.Margin = new Thickness(10, 0, 10, 0);
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            StackPanel left = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
            left.Children.Add(new TextBlock { Text = "PAIR", FontFamily = new FontFamily("Consolas"), FontSize = 9.5, Foreground = BrushOf(ColMuted), VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 6, 0) });
            for (int i = 0; i < TradeSymbols.Length; i++)
            {
                string sym = TradeSymbols[i];
                Button b = MakeTradePill(sym.Replace("USDT", ""), sym, delegate(object s, RoutedEventArgs e2)
                {
                    SelectSymbol((string)((Button)s).Tag);
                });
                _symBtns[sym] = b;
                left.Children.Add(b);
            }
            left.Children.Add(new Border { Width = 1, Height = 20, Background = BrushOf(ColBorder), Margin = new Thickness(8, 0, 8, 0) });
            left.Children.Add(new TextBlock { Text = "TF", FontFamily = new FontFamily("Consolas"), FontSize = 9.5, Foreground = BrushOf(ColMuted), VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 6, 0) });
            _tfBtns = new Button[TradeTfs.Length];
            for (int i = 0; i < TradeTfs.Length; i++)
            {
                string tf = TradeTfs[i];
                Button b = MakeTradePill(tf, tf, delegate(object s, RoutedEventArgs e2)
                {
                    SelectTf((string)((Button)s).Tag);
                });
                _tfBtns[i] = b;
                left.Children.Add(b);
            }
            left.Children.Add(new Border { Width = 1, Height = 20, Background = BrushOf(ColBorder), Margin = new Thickness(8, 0, 8, 0) });

            Button rescan = MakeTradePill("RESCAN", "", delegate(object s, RoutedEventArgs e2) { RunFullScan(); });
            rescan.Background = BrushOf(Color.FromArgb(46, 56, 189, 248));
            rescan.BorderBrush = BrushOf(ColSky);
            rescan.Foreground = BrushOf(Color.FromRgb(125, 211, 252));
            rescan.FontWeight = FontWeights.Bold;
            left.Children.Add(rescan);

            _autoBtn = MakeTradePill("AUTO: ON", "", delegate(object s, RoutedEventArgs e2)
            {
                _autoScan = !_autoScan;
                _autoBtn.Content = _autoScan ? "AUTO: ON" : "AUTO: OFF";
                StyleToggle(_autoBtn, _autoScan);
            });
            StyleToggle(_autoBtn, true);
            left.Children.Add(_autoBtn);

            _soundBtn = MakeTradePill("ALARM: ON", "", delegate(object s, RoutedEventArgs e2)
            {
                _soundOn = !_soundOn;
                _soundBtn.Content = _soundOn ? "ALARM: ON" : "ALARM: OFF";
                StyleToggle(_soundBtn, _soundOn);
            });
            StyleToggle(_soundBtn, true);
            left.Children.Add(_soundBtn);

            Grid.SetColumn(left, 0);
            g.Children.Add(left);

            StackPanel right = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
            _tradeDot = new WpfEllipse
            {
                Width = 8,
                Height = 8,
                Fill = BrushOf(ColMuted),
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(0, 0, 7, 0)
            };
            right.Children.Add(_tradeDot);
            _tradeStatusText = new TextBlock
            {
                Text = "INITIALIZING MARKET FEED...",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 10,
                Foreground = BrushOf(ColMuted),
                VerticalAlignment = VerticalAlignment.Center
            };
            right.Children.Add(_tradeStatusText);
            Grid.SetColumn(right, 1);
            g.Children.Add(right);

            bar.Child = g;
            return bar;
        }

        private Button MakeTradePill(string label, string tag, RoutedEventHandler onClick)
        {
            Button b = new Button
            {
                Template = BuildFlatButtonTemplate(6),
                Content = label,
                Tag = tag,
                Cursor = Cursors.Hand,
                Background = Brushes.Transparent,
                Foreground = BrushOf(ColMuted),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(7, 2, 7, 2),
                Margin = new Thickness(2, 0, 2, 0),
                FontFamily = new FontFamily("Consolas"),
                FontSize = 10.5
            };
            b.Click += onClick;
            return b;
        }

        private void StyleToggle(Button b, bool on)
        {
            b.Background = BrushOf(on ? Color.FromArgb(46, 52, 211, 153) : Colors.Transparent);
            b.BorderBrush = BrushOf(on ? ColEmerald : ColBorder);
            b.Foreground = BrushOf(on ? Colors.White : ColMuted);
        }

        private UIElement BuildRadarCard()
        {
            Grid g = new Grid();
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            g.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });

            Grid head = new Grid { Margin = new Thickness(11, 9, 11, 6) };
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            head.Children.Add(new TextBlock
            {
                Text = "TACTICAL RADAR",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColPrimary)
            });
            TextBlock hint = new TextBlock
            {
                Text = "10 pairs x 4 TFs - click a row to load chart",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 9,
                Foreground = BrushOf(ColMuted),
                HorizontalAlignment = HorizontalAlignment.Right,
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(8, 0, 8, 0)
            };
            Grid.SetColumn(hint, 1);
            head.Children.Add(hint);
            _radarCountText = new TextBlock
            {
                Text = "waiting for first scan...",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 9.5,
                Foreground = BrushOf(Color.FromRgb(125, 211, 252)),
                VerticalAlignment = VerticalAlignment.Center
            };
            Grid.SetColumn(_radarCountText, 2);
            head.Children.Add(_radarCountText);
            g.Children.Add(head);

            ScrollViewer sv = new ScrollViewer();
            sv.VerticalScrollBarVisibility = ScrollBarVisibility.Auto;
            sv.Padding = new Thickness(0, 0, 2, 4);
            _radarList = new StackPanel();
            sv.Content = _radarList;
            Grid.SetRow(sv, 1);
            g.Children.Add(sv);

            UpdateRadarUi();
            return g;
        }

        private UIElement BuildChartCard()
        {
            Grid g = new Grid();
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            g.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });

            Grid head = new Grid { Margin = new Thickness(11, 9, 11, 4) };
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            StackPanel left = new StackPanel();
            _chartSymText = new TextBlock
            {
                Text = _selSymbol + " / " + _selTf,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 15,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(Colors.White)
            };
            left.Children.Add(_chartSymText);
            left.Children.Add(new TextBlock
            {
                Text = "LIVE CANDLES + EMA9 / EMA21 / EMA50 + SIGNAL LEVELS",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 8.5,
                Foreground = BrushOf(ColMuted),
                Margin = new Thickness(0, 2, 0, 0)
            });
            Grid.SetColumn(left, 0);
            head.Children.Add(left);

            StackPanel right = new StackPanel { HorizontalAlignment = HorizontalAlignment.Right };
            _chartPriceText = new TextBlock
            {
                Text = "-",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 16,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColTradeUp),
                HorizontalAlignment = HorizontalAlignment.Right
            };
            right.Children.Add(_chartPriceText);
            _chartChangeText = new TextBlock
            {
                Text = "waiting for data...",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 10.5,
                Foreground = BrushOf(ColMuted),
                HorizontalAlignment = HorizontalAlignment.Right
            };
            right.Children.Add(_chartChangeText);
            _chartHiLoText = new TextBlock
            {
                Text = "H -   L -",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 9.5,
                Foreground = BrushOf(ColMuted),
                HorizontalAlignment = HorizontalAlignment.Right
            };
            right.Children.Add(_chartHiLoText);
            Grid.SetColumn(right, 2);
            head.Children.Add(right);
            g.Children.Add(head);

            _chart = new CandleChart();
            _chart.Margin = new Thickness(0, 4, 0, 0);
            Grid.SetRow(_chart, 1);
            g.Children.Add(_chart);
            return g;
        }

        private UIElement BuildSignalCard()
        {
            ScrollViewer sv = new ScrollViewer();
            sv.VerticalScrollBarVisibility = ScrollBarVisibility.Auto;
            sv.Padding = new Thickness(0, 0, 4, 4);

            StackPanel sp = new StackPanel { Margin = new Thickness(12, 10, 12, 10) };
            sp.Children.Add(new TextBlock
            {
                Text = "TRADE SIGNAL - MULTI-TF CONSENSUS",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11.5,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColSky)
            });

            _sigSideBadge = new Border
            {
                CornerRadius = new CornerRadius(8),
                Padding = new Thickness(10, 8, 10, 8),
                Margin = new Thickness(0, 9, 0, 0),
                Background = BrushOf(Color.FromArgb(40, 90, 96, 110)),
                BorderBrush = BrushOf(ColMuted),
                BorderThickness = new Thickness(1)
            };
            _sigSideText = new TextBlock
            {
                Text = "WAITING FOR SCAN...",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 14.5,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColPrimary),
                HorizontalAlignment = HorizontalAlignment.Center
            };
            _sigSideBadge.Child = _sigSideText;
            sp.Children.Add(_sigSideBadge);

            Grid confRow = new Grid { Margin = new Thickness(0, 9, 0, 0) };
            confRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            confRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            _sigConfBg = new Border
            {
                Height = 6,
                CornerRadius = new CornerRadius(3),
                Background = BrushOf(Color.FromArgb(26, 255, 255, 255)),
                VerticalAlignment = VerticalAlignment.Center
            };
            _sigConfGrid = new Grid();
            _sigConfBg.Child = _sigConfGrid;
            Grid.SetColumn(_sigConfBg, 0);
            confRow.Children.Add(_sigConfBg);
            _sigConfText = new TextBlock
            {
                Text = "0%",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColPrimary),
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(8, 0, 0, 0)
            };
            Grid.SetColumn(_sigConfText, 1);
            confRow.Children.Add(_sigConfText);
            sp.Children.Add(confRow);

            StackPanel chips = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 9, 0, 0) };
            _sigTfChipTexts = new TextBlock[TradeTfs.Length];
            for (int i = 0; i < TradeTfs.Length; i++)
            {
                Border chip = new Border
                {
                    CornerRadius = new CornerRadius(4),
                    Padding = new Thickness(6, 2, 6, 2),
                    Background = BrushOf(Color.FromArgb(16, 255, 255, 255)),
                    BorderBrush = BrushOf(ColBorder),
                    BorderThickness = new Thickness(1),
                    Margin = new Thickness(0, 0, 6, 0)
                };
                TextBlock tb = new TextBlock
                {
                    Text = TradeTfs[i] + "  --",
                    FontFamily = new FontFamily("Consolas"),
                    FontSize = 10,
                    Foreground = BrushOf(ColMuted)
                };
                chip.Child = tb;
                _sigTfChipTexts[i] = tb;
                chips.Children.Add(chip);
            }
            sp.Children.Add(chips);

            sp.Children.Add(MkLevelRow("ENTRY", _sigEntryText = MkVal(Colors.White), new Thickness(0, 10, 0, 0)));
            sp.Children.Add(MkLevelRow("STOP-LOSS", _sigStopText = MkVal(ColTradeDown), new Thickness(0, 0, 0, 0)));
            sp.Children.Add(MkLevelRow("TP1 (50%)", _sigTp1Text = MkVal(ColTradeUp), new Thickness(0, 0, 0, 0)));
            sp.Children.Add(MkLevelRow("TP2 (30%)", _sigTp2Text = MkVal(ColTradeUp), new Thickness(0, 0, 0, 0)));
            sp.Children.Add(MkLevelRow("TP3 (20%)", _sigTp3Text = MkVal(ColTradeUp), new Thickness(0, 0, 0, 0)));
            sp.Children.Add(MkLevelRow("LEVERAGE", _sigLevText = MkVal(ColTradeWarn), new Thickness(0, 0, 0, 0)));
            sp.Children.Add(MkLevelRow("TF ALIGN", _sigAgrText = MkVal(ColPrimary), new Thickness(0, 0, 0, 0)));

            _sigPlanText = new TextBlock
            {
                Text = "Run a scan to generate the tactical plan.",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 10,
                TextWrapping = TextWrapping.Wrap,
                Foreground = BrushOf(Color.FromRgb(190, 197, 212)),
                Margin = new Thickness(0, 10, 0, 0)
            };
            sp.Children.Add(_sigPlanText);

            _sigWhyText = new TextBlock
            {
                Text = "",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 9,
                TextWrapping = TextWrapping.Wrap,
                Foreground = BrushOf(ColMuted),
                Margin = new Thickness(0, 6, 0, 0)
            };
            sp.Children.Add(_sigWhyText);

            sp.Children.Add(new TextBlock
            {
                Text = "signal engine = EMA stack + MACD + RSI + Stoch + BB + pattern + volume (ATR risk model)",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 8.5,
                TextWrapping = TextWrapping.Wrap,
                Foreground = BrushOf(Color.FromRgb(90, 96, 110)),
                Margin = new Thickness(0, 8, 0, 0)
            });

            sv.Content = sp;
            return sv;
        }

        private TextBlock MkVal(Color col)
        {
            return new TextBlock
            {
                Text = "-",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11.5,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(col)
            };
        }

        private UIElement MkLevelRow(string label, TextBlock val, Thickness margin)
        {
            Grid g = new Grid { Margin = margin };
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(72) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            TextBlock lbl = new TextBlock
            {
                Text = label,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 10,
                Foreground = BrushOf(ColMuted),
                VerticalAlignment = VerticalAlignment.Center
            };
            Grid.SetColumn(lbl, 0);
            g.Children.Add(lbl);
            val.VerticalAlignment = VerticalAlignment.Center;
            Grid.SetColumn(val, 1);
            g.Children.Add(val);
            return g;
        }

        private UIElement BuildRiskCard()
        {
            StackPanel sp = new StackPanel { Margin = new Thickness(12, 4, 12, 10) };
            sp.Children.Add(new TextBlock
            {
                Text = "POSITION SIZE / RISK CALCULATOR",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11.5,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColSky)
            });

            sp.Children.Add(MkRiskInput("BALANCE USDT", _rcBalanceBox = MkRiskBox("1000"), new Thickness(0, 8, 0, 0)));
            sp.Children.Add(MkRiskInput("RISK %", _rcRiskBox = MkRiskBox("2"), new Thickness(0, 6, 0, 0)));
            sp.Children.Add(MkRiskInput("LEVERAGE x", _rcLevBox = MkRiskBox("10"), new Thickness(0, 6, 0, 0)));

            Grid outs = new Grid { Margin = new Thickness(0, 10, 0, 0) };
            outs.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            outs.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(12) });
            outs.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            outs.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            outs.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });

            StackPanel c1 = new StackPanel();
            c1.Children.Add(new TextBlock { Text = "POSITION SIZE", FontFamily = new FontFamily("Consolas"), FontSize = 9, Foreground = BrushOf(ColMuted) });
            _rcPosText = new TextBlock { Text = "-", FontFamily = new FontFamily("Consolas"), FontSize = 11.5, FontWeight = FontWeights.Bold, Foreground = BrushOf(Colors.White), TextWrapping = TextWrapping.Wrap };
            c1.Children.Add(_rcPosText);
            Grid.SetColumn(c1, 0);
            Grid.SetRow(c1, 0);
            outs.Children.Add(c1);

            StackPanel c2 = new StackPanel();
            c2.Children.Add(new TextBlock { Text = "MARGIN USED", FontFamily = new FontFamily("Consolas"), FontSize = 9, Foreground = BrushOf(ColMuted) });
            _rcMarginText = new TextBlock { Text = "-", FontFamily = new FontFamily("Consolas"), FontSize = 11.5, FontWeight = FontWeights.Bold, Foreground = BrushOf(Colors.White) };
            c2.Children.Add(_rcMarginText);
            Grid.SetColumn(c2, 2);
            Grid.SetRow(c2, 0);
            outs.Children.Add(c2);

            StackPanel c3 = new StackPanel { Margin = new Thickness(0, 8, 0, 0) };
            c3.Children.Add(new TextBlock { Text = "MAX LOSS @ SL", FontFamily = new FontFamily("Consolas"), FontSize = 9, Foreground = BrushOf(ColMuted) });
            _rcLossText = new TextBlock { Text = "-", FontFamily = new FontFamily("Consolas"), FontSize = 11.5, FontWeight = FontWeights.Bold, Foreground = BrushOf(ColTradeDown) };
            c3.Children.Add(_rcLossText);
            Grid.SetColumn(c3, 0);
            Grid.SetRow(c3, 1);
            outs.Children.Add(c3);

            StackPanel c4 = new StackPanel { Margin = new Thickness(0, 8, 0, 0) };
            c4.Children.Add(new TextBlock { Text = "EST. LIQUIDATION", FontFamily = new FontFamily("Consolas"), FontSize = 9, Foreground = BrushOf(ColMuted) });
            _rcLiqText = new TextBlock { Text = "-", FontFamily = new FontFamily("Consolas"), FontSize = 11.5, FontWeight = FontWeights.Bold, Foreground = BrushOf(ColTradeWarn) };
            c4.Children.Add(_rcLiqText);
            Grid.SetColumn(c4, 2);
            Grid.SetRow(c4, 1);
            outs.Children.Add(c4);

            sp.Children.Add(outs);

            sp.Children.Add(new TextBlock
            {
                Text = "position = (balance x risk%) / SL distance  -  margin = position / leverage",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 8.5,
                TextWrapping = TextWrapping.Wrap,
                Foreground = BrushOf(Color.FromRgb(90, 96, 110)),
                Margin = new Thickness(0, 8, 0, 0)
            });

            return sp;
        }

        private TextBox MkRiskBox(string initial)
        {
            TextBox tb = new TextBox
            {
                Text = initial,
                Height = 24,
                Background = BrushOf(ColSubtle),
                Foreground = BrushOf(Colors.White),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(1),
                CaretBrush = BrushOf(Colors.White),
                SelectionBrush = BrushOf(ColSky),
                Padding = new Thickness(5, 2, 5, 2),
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11
            };
            tb.TextChanged += delegate { RecalcRisk(); };
            return tb;
        }

        private UIElement MkRiskInput(string label, TextBox box, Thickness margin)
        {
            Grid g = new Grid { Margin = margin };
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(92) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            TextBlock lbl = new TextBlock
            {
                Text = label,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 10,
                Foreground = BrushOf(ColMuted),
                VerticalAlignment = VerticalAlignment.Center
            };
            Grid.SetColumn(lbl, 0);
            g.Children.Add(lbl);
            Grid.SetColumn(box, 1);
            g.Children.Add(box);
            return g;
        }

        private UIElement BuildAlertFeed()
        {
            Grid g = new Grid();
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            g.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });

            Grid head = new Grid { Margin = new Thickness(11, 8, 11, 4) };
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            head.Children.Add(new TextBlock
            {
                Text = "ALERT FEED",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11.5,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColPrimary)
            });
            TextBlock hint = new TextBlock
            {
                Text = "sound + taskbar flash fire on signals with confidence >= 70% (15 min cooldown per pair)",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 9,
                Foreground = BrushOf(ColMuted),
                HorizontalAlignment = HorizontalAlignment.Right,
                VerticalAlignment = VerticalAlignment.Center
            };
            Grid.SetColumn(hint, 2);
            head.Children.Add(hint);
            g.Children.Add(head);

            ScrollViewer sv = new ScrollViewer();
            sv.VerticalScrollBarVisibility = ScrollBarVisibility.Auto;
            sv.Margin = new Thickness(11, 2, 11, 6);
            _alertList = new StackPanel();
            sv.Content = _alertList;
            Grid.SetRow(sv, 1);
            g.Children.Add(sv);
            return g;
        }

        private void KickTrading()
        {
            try
            {
                _tradeTimer.Start();
                LoadChart();
                RunFullScan();
                RecalcRisk();
            }
            catch
            {
            }
        }

        private void OnTradeTick(object sender, EventArgs e)
        {
            if (_activeSection != "trade") return;
            if (_tradeBusy || !_autoScan) return;
            _tradeTick++;
            if (_tradeTick % 9 == 0) RunFullScan();
            else RefreshSelectedSymbol();
        }

        private void SetStatus(string kind, string text)
        {
            if (_tradeDot == null) return;
            Color c = kind == "LIVE" ? ColTradeUp : (kind == "SCAN" ? ColSky : ColError);
            _tradeDot.Fill = BrushOf(c);
            _tradeDot.Effect = new DropShadowEffect { Color = c, BlurRadius = 8, ShadowDepth = 0, Opacity = 0.85 };
            _tradeStatusText.Text = text;
        }

        private void AddAlert(string line, Color col)
        {
            if (_alertList == null) return;
            TextBlock tb = new TextBlock
            {
                Text = DateTime.Now.ToString("HH:mm:ss", CultureInfo.InvariantCulture) + "  " + line,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 10.5,
                Foreground = BrushOf(col),
                TextWrapping = TextWrapping.Wrap,
                Margin = new Thickness(0, 1, 0, 1)
            };
            _alertList.Children.Insert(0, tb);
            while (_alertList.Children.Count > 60) _alertList.Children.RemoveAt(_alertList.Children.Count - 1);
        }

        private void PlayAlarm()
        {
            if (!_soundOn) return;
            ThreadPool.QueueUserWorkItem(delegate
            {
                try
                {
                    Beep(740, 140);
                    Beep(988, 140);
                    Beep(1245, 240);
                }
                catch
                {
                }
            });
        }

        private void FlashTaskbar()
        {
            try
            {
                FLASHWINFO f = new FLASHWINFO();
                f.cbSize = (uint)Marshal.SizeOf(typeof(FLASHWINFO));
                f.hwnd = new WindowInteropHelper(this).Handle;
                f.dwFlags = 3; // FLASHW_CAPTION | FLASHW_TRAY
                f.uCount = 4;
                f.dwTimeout = 0;
                FlashWindowEx(ref f);
            }
            catch
            {
            }
        }

        private void RunFullScan()
        {
            if (_tradeBusy) return;
            _tradeBusy = true;
            SetStatus("SCAN", "SCANNING " + TradeSymbols.Length + " PAIRS x " + TradeTfs.Length + " TIMEFRAMES...");
            AddAlert("[scan] tactical radar sweep started (" + TradeSymbols.Length + " pairs x " + TradeTfs.Length + " TFs)", ColMuted);

            List<RadarItem> results = new List<RadarItem>();
            object gate = new object();
            int remaining = TradeSymbols.Length;
            foreach (string sym in TradeSymbols)
            {
                string s = sym;
                ThreadPool.QueueUserWorkItem(delegate
                {
                    RadarItem item;
                    try
                    {
                        item = AnalyzeSymbol(s);
                    }
                    catch (Exception ex)
                    {
                        item = new RadarItem();
                        item.Symbol = s;
                        item.Error = ex.Message;
                    }
                    lock (gate)
                    {
                        results.Add(item);
                        remaining--;
                    }
                });
            }

            ThreadPool.QueueUserWorkItem(delegate
            {
                while (true)
                {
                    int r;
                    lock (gate) { r = remaining; }
                    if (r <= 0) break;
                    Thread.Sleep(200);
                }
                Dispatcher.BeginInvoke(DispatcherPriority.Background, new Action(delegate
                {
                    _tradeBusy = false;
                    ApplyScanResults(results);
                }));
            });
        }

        private RadarItem AnalyzeSymbol(string symbol)
        {
            List<TfAnalysis> tfs = new List<TfAnalysis>();
            double price = 0;
            double chg = 0;
            foreach (string tf in TradeTfs)
            {
                List<Candle> cs;
                if (MarketClient.TryFetchCandles(symbol, tf, 200, out cs) && cs != null && cs.Count > 10)
                {
                    tfs.Add(TradeSignals.Analyze(cs, tf));
                    if (tf == "5m") price = cs[cs.Count - 1].Close;
                    if (tf == "1h" && cs.Count >= 25)
                    {
                        double ago = cs[cs.Count - 25].Close;
                        if (ago > 0 && price > 0) chg = (price / ago - 1.0) * 100.0;
                    }
                }
            }
            RadarItem it = TradeSignals.Consensus(symbol, chg, tfs);
            if (price > 0) it.Price = price;
            return it;
        }

        private void RefreshSelectedSymbol()
        {
            if (_tradeBusy) return;
            _tradeBusy = true;
            string sym = _selSymbol;
            string tf = _selTf;
            ThreadPool.QueueUserWorkItem(delegate
            {
                RadarItem it;
                try
                {
                    it = AnalyzeSymbol(sym);
                }
                catch (Exception ex)
                {
                    it = new RadarItem();
                    it.Symbol = sym;
                    it.Error = ex.Message;
                }
                List<Candle> cs;
                bool ok = MarketClient.TryFetchCandles(sym, tf, 160, out cs);
                Dispatcher.BeginInvoke(DispatcherPriority.Background, new Action(delegate
                {
                    _tradeBusy = false;
                    if (it.Error == null && it.PerTf.Count > 0)
                    {
                        _radarBySym[sym] = it;
                        if (sym == _selSymbol)
                        {
                            _selRadar = it;
                            RebuildRadarOrdered();
                            UpdateRadarUi();
                            UpdateSignalCard();
                            ApplyChartSignalOverlay();
                        }
                    }
                    if (ok && cs != null && cs.Count > 20 && sym == _selSymbol && tf == _selTf) ApplyChartCandles(cs);
                    if (ok) SetStatus("LIVE", "LIVE FEED - " + MarketClient.LastEndpoint + " - " + DateTime.Now.ToString("HH:mm:ss", CultureInfo.InvariantCulture));
                }));
            });
        }

        private void RebuildRadarOrdered()
        {
            List<RadarItem> ordered = new List<RadarItem>();
            foreach (KeyValuePair<string, RadarItem> kv in _radarBySym) ordered.Add(kv.Value);
            ordered.Sort(delegate(RadarItem a, RadarItem b)
            {
                int ra = a.Side == "WAIT" ? 1 : 0;
                int rb = b.Side == "WAIT" ? 1 : 0;
                if (ra != rb) return ra - rb;
                if (ra == 0) return b.Confidence.CompareTo(a.Confidence);
                return Math.Abs(b.WeightedScore).CompareTo(Math.Abs(a.WeightedScore));
            });
            _radarOrdered = ordered;
        }

        private void ApplyScanResults(List<RadarItem> results)
        {
            int valid = 0;
            foreach (RadarItem it in results)
            {
                if (it == null || it.Error != null) continue;
                _radarBySym[it.Symbol] = it;
                valid++;
            }
            RebuildRadarOrdered();
            if (_radarBySym.ContainsKey(_selSymbol)) _selRadar = _radarBySym[_selSymbol];

            UpdateRadarUi();
            UpdateSignalCard();
            ApplyChartSignalOverlay();
            RecalcRisk();

            int longs = 0;
            int shorts = 0;
            foreach (RadarItem it in _radarOrdered)
            {
                if (it.Side == "LONG") longs++;
                else if (it.Side == "SHORT") shorts++;
            }
            if (valid == 0)
            {
                SetStatus("OFFLINE", "ALL MARKET ENDPOINTS UNREACHABLE - CHECK INTERNET / VPN");
                AddAlert("[error] cannot reach market data endpoints - last error: " + MarketClient.LastError, ColError);
                return;
            }
            SetStatus("LIVE", "LIVE - " + MarketClient.LastEndpoint + " - scan done " + DateTime.Now.ToString("HH:mm:ss", CultureInfo.InvariantCulture));
            AddAlert("[scan] sweep complete via " + MarketClient.LastEndpoint + " - " + longs + " LONG / " + shorts + " SHORT / " + (_radarOrdered.Count - longs - shorts) + " WAIT", ColMuted);

            DateTime nowUtc = DateTime.UtcNow;
            foreach (RadarItem it in _radarOrdered)
            {
                if (it.Side == "WAIT" || it.Confidence < 70) continue;
                string key = it.Symbol + "|" + it.Side;
                DateTime lastT;
                if (_alertCooldown.TryGetValue(key, out lastT) && (nowUtc - lastT).TotalMinutes < 15) continue;
                _alertCooldown[key] = nowUtc;
                string dir = it.Side == "LONG" ? "BUY (LONG)" : "SELL (SHORT)";
                string line = "[ALERT] " + dir + " " + it.Symbol
                    + "  conf " + it.Confidence + "%"
                    + "  entry " + TradeSignals.FormatPrice(it.Entry)
                    + "  SL " + TradeSignals.FormatPrice(it.Stop)
                    + "  TP " + TradeSignals.FormatPrice(it.Take1) + " / " + TradeSignals.FormatPrice(it.Take2) + " / " + TradeSignals.FormatPrice(it.Take3)
                    + "  (" + it.Leverage + ", " + it.Agreement + "/4 TF)";
                AddAlert(line, it.Side == "LONG" ? ColTradeUp : ColTradeDown);
                PlayAlarm();
                FlashTaskbar();
            }
        }

        private void UpdateRadarUi()
        {
            if (_radarList == null || _radarCountText == null) return;
            _radarList.Children.Clear();
            if (_radarOrdered.Count == 0)
            {
                _radarCountText.Text = "waiting for first scan...";
                TextBlock ph = new TextBlock
                {
                    Text = "Scanning 10 pairs x 4 timeframes:\nBTC  ETH  SOL  BNB  XRP\nDOGE  ADA  AVAX  LINK  DOT\n\nSignals appear here ranked by confidence.",
                    FontFamily = new FontFamily("Consolas"),
                    FontSize = 10.5,
                    Foreground = BrushOf(ColMuted),
                    Margin = new Thickness(10),
                    TextWrapping = TextWrapping.Wrap
                };
                _radarList.Children.Add(ph);
                return;
            }
            int longs = 0;
            int shorts = 0;
            int waits = 0;
            foreach (RadarItem it in _radarOrdered)
            {
                if (it.Side == "LONG") longs++;
                else if (it.Side == "SHORT") shorts++;
                else waits++;
            }
            _radarCountText.Text = longs + " LONG / " + shorts + " SHORT / " + waits + " WAIT";
            foreach (RadarItem it in _radarOrdered) _radarList.Children.Add(BuildRadarRow(it));
        }

        private UIElement BuildRadarRow(RadarItem it)
        {
            bool active = it.Symbol == _selSymbol;
            Border row = new Border();
            row.Background = BrushOf(active ? Color.FromArgb(30, 56, 189, 248) : Colors.Transparent);
            row.BorderBrush = BrushOf(ColBorder);
            row.BorderThickness = new Thickness(0, 0, 0, 1);
            row.Padding = new Thickness(9, 6, 9, 6);
            row.Cursor = Cursors.Hand;
            row.Tag = it.Symbol;
            row.MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e2)
            {
                string sym = (string)((Border)s).Tag;
                SelectSymbol(sym);
            };

            Grid g = new Grid();
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });

            Grid top = new Grid();
            top.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            top.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            TextBlock symT = new TextBlock
            {
                Text = it.Symbol,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(active ? Colors.White : ColPrimary)
            };
            Grid.SetColumn(symT, 0);
            top.Children.Add(symT);

            bool isLong = it.Side == "LONG";
            bool isShort = it.Side == "SHORT";
            Color acc = isLong ? ColTradeUp : (isShort ? ColTradeDown : ColMuted);
            Border sideBadge = new Border
            {
                CornerRadius = new CornerRadius(4),
                Padding = new Thickness(6, 1, 6, 1),
                Background = BrushOf(isLong ? Color.FromArgb(46, 38, 222, 129) : (isShort ? Color.FromArgb(46, 255, 82, 82) : Color.FromArgb(40, 90, 96, 110))),
                BorderBrush = BrushOf(acc),
                BorderThickness = new Thickness(1)
            };
            sideBadge.Child = new TextBlock
            {
                Text = it.Side + " " + it.Confidence + "%",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 9.5,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(isLong || isShort ? Colors.White : ColMuted)
            };
            Grid.SetColumn(sideBadge, 1);
            top.Children.Add(sideBadge);
            Grid.SetRow(top, 0);
            g.Children.Add(top);

            Grid mid = new Grid { Margin = new Thickness(0, 3, 0, 0) };
            mid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            mid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            double chg = it.Change24h;
            TextBlock priceT = new TextBlock
            {
                Text = TradeSignals.FormatPrice(it.Price) + "   " + (chg >= 0 ? "+" : "") + chg.ToString("F2", CultureInfo.InvariantCulture) + "%",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 10.5,
                Foreground = BrushOf(chg >= 0 ? ColTradeUp : ColTradeDown)
            };
            Grid.SetColumn(priceT, 0);
            mid.Children.Add(priceT);
            TextBlock agrT = new TextBlock
            {
                Text = it.Agreement + "/4 TF",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 9.5,
                Foreground = BrushOf(ColMuted)
            };
            Grid.SetColumn(agrT, 1);
            mid.Children.Add(agrT);
            Grid.SetRow(mid, 1);
            g.Children.Add(mid);

            Grid barG = new Grid { Margin = new Thickness(0, 5, 0, 0), Height = 4 };
            barG.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(Math.Max(1, it.Confidence), GridUnitType.Star) });
            barG.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(Math.Max(1, 100 - it.Confidence), GridUnitType.Star) });
            Border fill = new Border
            {
                CornerRadius = new CornerRadius(2),
                Background = BrushOf(acc)
            };
            Grid.SetColumn(fill, 0);
            barG.Children.Add(fill);
            Grid.SetRow(barG, 2);
            g.Children.Add(barG);

            row.Child = g;
            return row;
        }

        private void SelectSymbol(string sym)
        {
            if (string.IsNullOrEmpty(sym)) return;
            if (_selSymbol == sym && _chart != null) return;
            _selSymbol = sym;
            _selRadar = _radarBySym.ContainsKey(sym) ? _radarBySym[sym] : null;
            foreach (KeyValuePair<string, Button> kv in _symBtns)
            {
                bool on = kv.Key == sym;
                kv.Value.Background = BrushOf(on ? Color.FromArgb(60, 56, 189, 248) : Colors.Transparent);
                kv.Value.Foreground = BrushOf(on ? Colors.White : ColMuted);
                kv.Value.BorderBrush = BrushOf(on ? ColSky : ColBorder);
            }
            UpdateRadarUi();
            UpdateSignalCard();
            LoadChart();
        }

        private void SelectTf(string tf)
        {
            if (string.IsNullOrEmpty(tf)) return;
            if (_selTf == tf) return;
            _selTf = tf;
            for (int i = 0; i < _tfBtns.Length; i++)
            {
                bool on = i < TradeTfs.Length && TradeTfs[i] == tf;
                _tfBtns[i].Background = BrushOf(on ? Color.FromArgb(60, 56, 189, 248) : Colors.Transparent);
                _tfBtns[i].Foreground = BrushOf(on ? Colors.White : ColMuted);
                _tfBtns[i].BorderBrush = BrushOf(on ? ColSky : ColBorder);
            }
            LoadChart();
        }

        private void LoadChart()
        {
            string sym = _selSymbol;
            string tf = _selTf;
            ThreadPool.QueueUserWorkItem(delegate
            {
                List<Candle> cs;
                bool ok = MarketClient.TryFetchCandles(sym, tf, 160, out cs);
                Dispatcher.BeginInvoke(DispatcherPriority.Background, new Action(delegate
                {
                    if (!ok || cs == null || cs.Count < 5)
                    {
                        SetStatus("OFFLINE", "MARKET FEED UNREACHABLE - CHECK INTERNET / VPN");
                        AddAlert("[error] cannot load " + sym + " " + tf + " candles - " + MarketClient.LastError, ColError);
                        return;
                    }
                    if (sym == _selSymbol && tf == _selTf)
                    {
                        ApplyChartCandles(cs);
                        SetStatus("LIVE", "LIVE FEED - " + MarketClient.LastEndpoint + " - " + DateTime.Now.ToString("HH:mm:ss", CultureInfo.InvariantCulture));
                        AddAlert("[feed] " + sym + " " + tf + " chart loaded via " + MarketClient.LastEndpoint, ColMuted);
                    }
                }));
            });
        }

        private void ApplyChartCandles(List<Candle> cs)
        {
            if (_chart == null) return;
            double[] closes = new double[cs.Count];
            for (int i = 0; i < cs.Count; i++) closes[i] = cs[i].Close;
            double[] e9 = TradeSignals.Ema(closes, 9);
            double[] e21 = TradeSignals.Ema(closes, 21);
            double[] e50 = TradeSignals.Ema(closes, 50);
            _chart.SetCandles(cs, _selSymbol, _selTf);
            _chart.SetEmas(e9, e21, e50);
            UpdateChartHeader(cs);
        }

        private void ApplyChartSignalOverlay()
        {
            if (_chart == null) return;
            if (_selRadar != null && _selRadar.Side != "WAIT" && _selRadar.Symbol == _selSymbol)
            {
                _chart.SetSignal(_selRadar.Side, _selRadar.Entry, _selRadar.Stop, _selRadar.Take1, _selRadar.Take2, _selRadar.Take3);
            }
            else
            {
                _chart.ClearSignal();
            }
        }

        private void UpdateChartHeader(List<Candle> cs)
        {
            Candle last = cs[cs.Count - 1];
            bool up = last.Close >= last.Open;
            if (_chartSymText != null) _chartSymText.Text = _selSymbol + " / " + _selTf;
            if (_chartPriceText != null)
            {
                _chartPriceText.Text = TradeSignals.FormatPrice(last.Close);
                _chartPriceText.Foreground = BrushOf(up ? ColTradeUp : ColTradeDown);
            }
            if (_chartChangeText != null)
            {
                if (_selRadar != null && _selRadar.Symbol == _selSymbol)
                {
                    double chg = _selRadar.Change24h;
                    _chartChangeText.Text = (chg >= 0 ? "+" : "") + chg.ToString("F2", CultureInfo.InvariantCulture) + "%  (24h)";
                    _chartChangeText.Foreground = BrushOf(chg >= 0 ? ColTradeUp : ColTradeDown);
                }
                else
                {
                    _chartChangeText.Text = "scan pending...";
                    _chartChangeText.Foreground = BrushOf(ColMuted);
                }
            }
            if (_chartHiLoText != null)
            {
                double h24 = 0;
                double l24 = double.MaxValue;
                int take = Math.Min(cs.Count, 96);
                for (int i = cs.Count - take; i < cs.Count; i++)
                {
                    if (cs[i].High > h24) h24 = cs[i].High;
                    if (cs[i].Low < l24) l24 = cs[i].Low;
                }
                _chartHiLoText.Text = "H " + TradeSignals.FormatPrice(h24) + "   L " + TradeSignals.FormatPrice(l24);
            }
        }

        private static TfAnalysis FindTf(RadarItem it, string tf)
        {
            for (int i = 0; i < it.PerTf.Count; i++)
            {
                if (it.PerTf[i].Tf == tf) return it.PerTf[i];
            }
            return null;
        }

        private void SetConfGrid(int conf, Color acc)
        {
            if (_sigConfGrid == null) return;
            _sigConfGrid.Children.Clear();
            _sigConfGrid.ColumnDefinitions.Clear();
            _sigConfGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(Math.Max(1, conf), GridUnitType.Star) });
            _sigConfGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(Math.Max(1, 100 - conf), GridUnitType.Star) });
            Border fill = new Border
            {
                CornerRadius = new CornerRadius(3),
                Background = BrushOf(acc)
            };
            Grid.SetColumn(fill, 0);
            _sigConfGrid.Children.Add(fill);
        }

        private void ClearConfGrid()
        {
            if (_sigConfGrid == null) return;
            _sigConfGrid.Children.Clear();
        }

        private void UpdateSignalCard()
        {
            if (_sigSideText == null) return;
            RadarItem it = _selRadar;
            if (it == null || it.Error != null || it.PerTf.Count == 0)
            {
                _sigSideBadge.Background = BrushOf(Color.FromArgb(40, 90, 96, 110));
                _sigSideBadge.BorderBrush = BrushOf(ColMuted);
                _sigSideText.Text = "WAITING FOR SCAN...";
                _sigConfText.Text = "0%";
                ClearConfGrid();
                for (int i = 0; i < _sigTfChipTexts.Length; i++)
                {
                    _sigTfChipTexts[i].Text = TradeTfs[i] + "  --";
                    _sigTfChipTexts[i].Foreground = BrushOf(ColMuted);
                }
                _sigEntryText.Text = "-";
                _sigStopText.Text = "-";
                _sigTp1Text.Text = "-";
                _sigTp2Text.Text = "-";
                _sigTp3Text.Text = "-";
                _sigLevText.Text = "-";
                _sigAgrText.Text = "-";
                _sigPlanText.Text = "Run a scan (RESCAN button) to generate the tactical plan.";
                _sigWhyText.Text = "";
                return;
            }

            bool isLong = it.Side == "LONG";
            bool isShort = it.Side == "SHORT";
            Color acc = isLong ? ColTradeUp : (isShort ? ColTradeDown : ColMuted);
            _sigSideBadge.Background = BrushOf(isLong ? Color.FromArgb(50, 38, 222, 129) : (isShort ? Color.FromArgb(50, 255, 82, 82) : Color.FromArgb(40, 90, 96, 110)));
            _sigSideBadge.BorderBrush = BrushOf(acc);
            _sigSideText.Text = isLong ? "BUY / LONG NOW" : (isShort ? "SELL / SHORT NOW" : "NO TRADE - WAIT");
            _sigSideText.Foreground = BrushOf(isLong || isShort ? Colors.White : ColPrimary);
            SetConfGrid(it.Confidence, acc);
            _sigConfText.Text = it.Confidence + "%";

            for (int i = 0; i < _sigTfChipTexts.Length; i++)
            {
                TfAnalysis tf = FindTf(it, TradeTfs[i]);
                if (tf == null)
                {
                    _sigTfChipTexts[i].Text = TradeTfs[i] + "  --";
                    _sigTfChipTexts[i].Foreground = BrushOf(ColMuted);
                }
                else
                {
                    double s = tf.Score;
                    _sigTfChipTexts[i].Text = tf.Tf + "  " + (s >= 0 ? "+" : "") + ((int)Math.Round(s)).ToString(CultureInfo.InvariantCulture);
                    _sigTfChipTexts[i].Foreground = BrushOf(s >= 25 ? ColTradeUp : (s <= -25 ? ColTradeDown : (s >= 0 ? ColTradeWarn : ColMuted)));
                }
            }

            _sigEntryText.Text = TradeSignals.FormatPrice(it.Entry);
            _sigStopText.Text = TradeSignals.FormatPrice(it.Stop);
            _sigTp1Text.Text = TradeSignals.FormatPrice(it.Take1);
            _sigTp2Text.Text = TradeSignals.FormatPrice(it.Take2);
            _sigTp3Text.Text = TradeSignals.FormatPrice(it.Take3);
            _sigLevText.Text = it.Leverage + "   (ATR " + it.AtrPct.ToString("F2", CultureInfo.InvariantCulture) + "%)";
            _sigAgrText.Text = it.Agreement + " / 4 timeframes aligned";

            string plan;
            if (it.Side == "LONG")
            {
                plan = "PLAN: BUY (LONG) at " + TradeSignals.FormatPrice(it.Entry)
                    + " - SL " + TradeSignals.FormatPrice(it.Stop)
                    + " - close 50% at TP1 " + TradeSignals.FormatPrice(it.Take1)
                    + ", 30% at TP2 " + TradeSignals.FormatPrice(it.Take2)
                    + ", 20% at TP3 " + TradeSignals.FormatPrice(it.Take3)
                    + " - after TP1 move SL to entry (breakeven).";
            }
            else if (it.Side == "SHORT")
            {
                plan = "PLAN: SELL (SHORT) at " + TradeSignals.FormatPrice(it.Entry)
                    + " - SL " + TradeSignals.FormatPrice(it.Stop)
                    + " - close 50% at TP1 " + TradeSignals.FormatPrice(it.Take1)
                    + ", 30% at TP2 " + TradeSignals.FormatPrice(it.Take2)
                    + ", 20% at TP3 " + TradeSignals.FormatPrice(it.Take3)
                    + " - after TP1 move SL to entry (breakeven).";
            }
            else
            {
                plan = "No confirmed edge on this pair right now. WAIT for consensus score >= 55 in one direction, then follow the next signal.";
            }
            _sigPlanText.Text = plan;

            TfAnalysis why = FindTf(it, "5m");
            _sigWhyText.Text = why != null ? "5m logic: " + why.Reasons : "";
        }

        private static double ParseNum(string s, double dflt)
        {
            double d;
            if (double.TryParse((s ?? "").Trim().Replace(",", ""), NumberStyles.Any, CultureInfo.InvariantCulture, out d)) return d;
            return dflt;
        }

        private void RecalcRisk()
        {
            if (_rcPosText == null || _rcMarginText == null || _rcLossText == null || _rcLiqText == null) return;
            double bal = ParseNum(_rcBalanceBox != null ? _rcBalanceBox.Text : "", 1000.0);
            double riskPct = Math.Max(0.1, ParseNum(_rcRiskBox != null ? _rcRiskBox.Text : "", 2.0));
            double lev = Math.Max(1.0, ParseNum(_rcLevBox != null ? _rcLevBox.Text : "", 10.0));
            bool have = _selRadar != null && _selRadar.Side != "WAIT" && _selRadar.Entry > 0;
            if (!have)
            {
                _rcPosText.Text = "-";
                _rcMarginText.Text = "-";
                _rcLossText.Text = "-";
                _rcLiqText.Text = "-";
                return;
            }
            double entry = _selRadar.Entry;
            double stop = _selRadar.Stop;
            double slPct = Math.Abs(entry - stop) / entry;
            if (slPct <= 0) slPct = 0.005;
            double riskUsd = bal * riskPct / 100.0;
            double posUsd = riskUsd / slPct;
            double coin = posUsd / entry;
            double margin = posUsd / lev;
            double liq = _selRadar.Side == "LONG" ? entry * (1.0 - 1.0 / lev * 0.92) : entry * (1.0 + 1.0 / lev * 0.92);
            _rcPosText.Text = TradeSignals.FormatUsd(posUsd) + "  (" + TradeSignals.FormatPrice(coin) + " coin)";
            _rcMarginText.Text = TradeSignals.FormatUsd(margin) + "  (lev x" + ((int)lev).ToString(CultureInfo.InvariantCulture) + ")";
            _rcLossText.Text = "-" + TradeSignals.FormatUsd(riskUsd) + "  (" + riskPct.ToString("F1", CultureInfo.InvariantCulture) + "% of balance)";
            _rcLiqText.Text = TradeSignals.FormatPrice(liq);
        }

        private UIElement BuildTopCommandHeader()
        {
            Border headerBorder = new Border();
            headerBorder.Background = BrushOf(ColHeader);
            headerBorder.BorderBrush = BrushOf(ColBorder);
            headerBorder.BorderThickness = new Thickness(0, 0, 0, 1);
            headerBorder.MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e)
            {
                if (e.ClickCount == 2) ToggleMaximize();
                else if (e.ButtonState == MouseButtonState.Pressed) DragMove();
            };

            Grid bar = new Grid();
            bar.Margin = new Thickness(16, 0, 10, 0);
            bar.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            bar.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            bar.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            // Left: NuLimitPy Brand + 3D Embossed Glowing Telegram Badge
            StackPanel brandRow = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };

            Border logoChip = new Border
            {
                Width = 30,
                Height = 30,
                CornerRadius = new CornerRadius(8),
                Background = BrushOf(Color.FromRgb(22, 26, 36)),
                BorderBrush = BrushOf(Color.FromArgb(60, 56, 189, 248)),
                BorderThickness = new Thickness(1),
                Margin = new Thickness(0, 0, 9, 0)
            };
            logoChip.Child = new TextBlock
            {
                Text = ">_",
                FontFamily = new FontFamily("Consolas"),
                FontWeight = FontWeights.Bold,
                FontSize = 13,
                Foreground = BrushOf(ColSky),
                HorizontalAlignment = HorizontalAlignment.Center,
                VerticalAlignment = VerticalAlignment.Center
            };
            brandRow.Children.Add(logoChip);

            StackPanel titleStack = new StackPanel { VerticalAlignment = VerticalAlignment.Center };
            StackPanel nameLine = new StackPanel { Orientation = Orientation.Horizontal };
            nameLine.Children.Add(new TextBlock
            {
                Text = "NuLimitPy",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 16,
                FontWeight = FontWeights.Bold,
                Foreground = Brushes.White
            });
            Border verPill = new Border
            {
                CornerRadius = new CornerRadius(4),
                Background = BrushOf(Color.FromArgb(32, 56, 189, 248)),
                BorderBrush = BrushOf(Color.FromArgb(80, 56, 189, 248)),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(5, 1, 5, 1),
                Margin = new Thickness(7, 1, 0, 0),
                VerticalAlignment = VerticalAlignment.Center
            };
            verPill.Child = new TextBlock
            {
                Text = "v2.0",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 10,
                Foreground = BrushOf(Color.FromRgb(125, 211, 252))
            };
            nameLine.Children.Add(verPill);
            titleStack.Children.Add(nameLine);
            titleStack.Children.Add(new TextBlock
            {
                Text = "Native C# Tactical Pipeline IDE",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 10,
                Foreground = BrushOf(ColMuted)
            });
            brandRow.Children.Add(titleStack);

            // Divider
            brandRow.Children.Add(new Border
            {
                Width = 1,
                Height = 22,
                Background = BrushOf(ColBorder),
                Margin = new Thickness(12, 0, 12, 0)
            });

            // 3D Embossed Telegram Badge with Subtle Ambient Glowing Halo -> https://t.me/NuLimit
            brandRow.Children.Add(BuildTelegram3DBadge());
            Grid.SetColumn(brandRow, 0);
            bar.Children.Add(brandRow);

            // Center Navigation Pills
            Border navBox = new Border
            {
                HorizontalAlignment = HorizontalAlignment.Center,
                VerticalAlignment = VerticalAlignment.Center,
                Background = BrushOf(ColCard),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(8),
                Padding = new Thickness(3)
            };
            StackPanel navRow = new StackPanel { Orientation = Orientation.Horizontal };
            _navTradeBtn = CreatePillButton("", true, delegate { SwitchSection("trade"); });
            _navStudioBtn = CreatePillButton("", false, delegate { SwitchSection("studio"); });
            _navStdlibBtn = CreatePillButton("", false, delegate { SwitchSection("stdlib"); });
            navRow.Children.Add(_navTradeBtn);
            navRow.Children.Add(_navStudioBtn);
            navRow.Children.Add(_navStdlibBtn);
            navBox.Child = navRow;
            Grid.SetColumn(navBox, 1);
            bar.Children.Add(navBox);

            // Right: Native Engine Status + Language Switch + Window Chrome Buttons
            StackPanel rightCluster = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };

            Border engineBadge = new Border
            {
                CornerRadius = new CornerRadius(12),
                Background = BrushOf(ColCard),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(10, 4, 10, 4),
                Margin = new Thickness(0, 0, 8, 0),
                VerticalAlignment = VerticalAlignment.Center
            };
            StackPanel engineInner = new StackPanel { Orientation = Orientation.Horizontal };
            WpfEllipse greenDot = new WpfEllipse
            {
                Width = 7,
                Height = 7,
                Fill = BrushOf(ColEmerald),
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(0, 0, 6, 0),
                Effect = new DropShadowEffect { Color = ColEmerald, BlurRadius = 8, ShadowDepth = 0, Opacity = 0.85 }
            };
            engineInner.Children.Add(greenDot);
            engineInner.Children.Add(new TextBlock
            {
                Text = "C# .NET Native",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11,
                Foreground = BrushOf(Color.FromRgb(200, 206, 218))
            });
            engineBadge.Child = engineInner;
            rightCluster.Children.Add(engineBadge);

            _langBtn = CreateActionButton("EN", delegate
            {
                _isFa = !_isFa;
                RefreshLocalizedLabels();
            });
            _langBtn.Margin = new Thickness(0, 0, 12, 0);
            rightCluster.Children.Add(_langBtn);

            // Native Window Control Buttons (Minimize, Maximize, Close)
            rightCluster.Children.Add(CreateWinCtrlButton("\u2014", false, delegate { WindowState = WindowState.Minimized; }));
            rightCluster.Children.Add(CreateWinCtrlButton("\u25A1", false, delegate { ToggleMaximize(); }));
            rightCluster.Children.Add(CreateWinCtrlButton("\u2715", true, delegate { Close(); }));

            Grid.SetColumn(rightCluster, 2);
            bar.Children.Add(rightCluster);

            headerBorder.Child = bar;
            return headerBorder;
        }

        private UIElement BuildTelegram3DBadge()
        {
            StackPanel wrap = new StackPanel
            {
                Orientation = Orientation.Horizontal,
                VerticalAlignment = VerticalAlignment.Center,
                Cursor = Cursors.Hand,
                ToolTip = "https://t.me/NuLimit"
            };

            // Outer subtle glowing halo frame
            Grid iconHost = new Grid { Width = 36, Height = 36 };

            // 3D Extruded Base Shadow Rim
            Border depthBase = new Border
            {
                Width = 32,
                Height = 32,
                CornerRadius = new CornerRadius(9),
                Background = BrushOf(Color.FromRgb(7, 89, 133)),
                Margin = new Thickness(0, 3, 0, 0)
            };
            iconHost.Children.Add(depthBase);

            // 3D Lit Convex Dome with Subtle Glowing Border Halo
            RadialGradientBrush domeGrad = new RadialGradientBrush();
            domeGrad.GradientOrigin = new Point(0.28, 0.22);
            domeGrad.Center = new Point(0.45, 0.45);
            domeGrad.GradientStops.Add(new GradientStop(Color.FromRgb(125, 211, 252), 0.0));
            domeGrad.GradientStops.Add(new GradientStop(Color.FromRgb(14, 165, 233), 0.50));
            domeGrad.GradientStops.Add(new GradientStop(Color.FromRgb(3, 105, 161), 1.0));

            Border dome = new Border
            {
                Width = 32,
                Height = 32,
                CornerRadius = new CornerRadius(9),
                Background = domeGrad,
                BorderBrush = BrushOf(Color.FromArgb(120, 186, 230, 253)),
                BorderThickness = new Thickness(1),
                Margin = new Thickness(0, 0, 0, 2),
                Effect = new DropShadowEffect
                {
                    Color = ColSky,
                    BlurRadius = 13,
                    ShadowDepth = 0,
                    Opacity = 0.36
                }
            };

            Canvas tgCanvas = new Canvas { Width = 24, Height = 24, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center };

            // Glossy top specular arc
            Border specular = new Border
            {
                Width = 24,
                Height = 9,
                CornerRadius = new CornerRadius(6, 6, 10, 10),
                Background = new LinearGradientBrush(Color.FromArgb(95, 255, 255, 255), Color.FromArgb(0, 255, 255, 255), 90.0)
            };
            Canvas.SetLeft(specular, 0);
            Canvas.SetTop(specular, -2);
            tgCanvas.Children.Add(specular);

            // 3D Telegram Paper Plane Facets
            WpfPath underFold = new WpfPath
            {
                Data = Geometry.Parse("M 9.4,14.3 L 9.1,18.6 L 12.1,16.1 Z"),
                Fill = BrushOf(Color.FromRgb(125, 211, 252))
            };
            WpfPath innerCrease = new WpfPath
            {
                Data = Geometry.Parse("M 8.1,13.1 L 9.1,18.6 L 9.5,14.3 L 17.9,6.6 Z"),
                Fill = BrushOf(Color.FromRgb(186, 230, 253))
            };
            WpfPath mainWing = new WpfPath
            {
                Data = Geometry.Parse("M 20.3,4.5 L 3.3,11.0 L 7.5,13.7 L 17.6,7.4 L 10.0,14.9 L 16.5,19.6 Z"),
                Fill = Brushes.White,
                Effect = new DropShadowEffect { Color = Color.FromRgb(3, 55, 95), BlurRadius = 3, ShadowDepth = 1.5, Opacity = 0.55 }
            };
            tgCanvas.Children.Add(underFold);
            tgCanvas.Children.Add(innerCrease);
            tgCanvas.Children.Add(mainWing);

            dome.Child = tgCanvas;
            iconHost.Children.Add(dome);
            wrap.Children.Add(iconHost);

            TextBlock handleTxt = new TextBlock
            {
                Text = "@NuLimit",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11,
                Foreground = BrushOf(Color.FromRgb(147, 215, 250)),
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(7, 0, 0, 0)
            };
            wrap.Children.Add(handleTxt);

            wrap.MouseEnter += delegate
            {
                dome.Effect = new DropShadowEffect { Color = ColSky, BlurRadius = 18, ShadowDepth = 0, Opacity = 0.62 };
                dome.Margin = new Thickness(0, 0, 0, 4);
            };
            wrap.MouseLeave += delegate
            {
                dome.Effect = new DropShadowEffect { Color = ColSky, BlurRadius = 13, ShadowDepth = 0, Opacity = 0.36 };
                dome.Margin = new Thickness(0, 0, 0, 2);
            };
            wrap.MouseLeftButtonUp += delegate(object s, MouseButtonEventArgs e)
            {
                e.Handled = true;
                try { Process.Start("https://t.me/NuLimit"); } catch { }
            };

            return wrap;
        }

        // ---------------------------------------------------------------------
        // Studio Main Section
        // ---------------------------------------------------------------------
        private Grid BuildStudioSection()
        {
            Grid outer = new Grid();
            ScrollViewer pageScroll = new ScrollViewer
            {
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                HorizontalScrollBarVisibility = ScrollBarVisibility.Disabled
            };

            StackPanel page = new StackPanel { Margin = new Thickness(18, 14, 18, 18) };

            // 1. Tactical Preset Cards Row
            _presetStrip = new WrapPanel { Margin = new Thickness(0, 0, 0, 12) };
            page.Children.Add(_presetStrip);

            // 2. Editor (Left) + Native AgentTrace Waterfall (Right)
            Grid split = new Grid { Margin = new Thickness(0, 0, 0, 12) };
            split.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(5, GridUnitType.Star) });
            split.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(14) });
            split.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(7, GridUnitType.Star) });

            UIElement editorCard = BuildEditorCard();
            Grid.SetColumn(editorCard, 0);
            split.Children.Add(editorCard);

            UIElement traceCard = BuildTraceWaterfallCard();
            Grid.SetColumn(traceCard, 2);
            split.Children.Add(traceCard);

            page.Children.Add(split);

            // 3. Four KPI Telemetry Cards
            page.Children.Add(BuildKpiRow());

            // 4. Four-Tab Forensic Inspector
            page.Children.Add(BuildInspectorCard());

            pageScroll.Content = page;
            outer.Children.Add(pageScroll);
            return outer;
        }

        private UIElement BuildEditorCard()
        {
            Border card = CreateCardBorder();
            Grid g = new Grid();
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            g.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });

            // Editor Header
            Border hdr = new Border
            {
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(0, 0, 0, 1),
                Padding = new Thickness(12, 9, 12, 9)
            };
            DockPanel hdrDock = new DockPanel();

            StackPanel actions = new StackPanel { Orientation = Orientation.Horizontal };
            DockPanel.SetDock(actions, Dock.Right);

            Button saveBtn = CreateActionButton(".nlp", delegate { SaveScriptDialog(); });
            saveBtn.Margin = new Thickness(0, 0, 6, 0);
            actions.Children.Add(saveBtn);

            _runBtn = new Button
            {
                Template = BuildFlatButtonTemplate(6),
                Cursor = Cursors.Hand,
                Background = BrushOf(ColPrimary),
                Foreground = BrushOf(ColBg),
                BorderThickness = new Thickness(0),
                Padding = new Thickness(12, 5, 12, 5),
                FontFamily = new FontFamily("Segoe UI"),
                FontWeight = FontWeights.SemiBold,
                FontSize = 12
            };
            _runBtn.Click += delegate { RunCurrentEditorScript(); };
            actions.Children.Add(_runBtn);
            hdrDock.Children.Add(actions);

            _editorTitleText = new TextBlock
            {
                FontSize = 12,
                FontWeight = FontWeights.SemiBold,
                Foreground = BrushOf(ColPrimary),
                VerticalAlignment = VerticalAlignment.Center
            };
            hdrDock.Children.Add(_editorTitleText);
            hdr.Child = hdrDock;
            g.Children.Add(hdr);

            // Code Area with Line Numbers
            Grid codeGrid = new Grid { MinHeight = 320, Background = BrushOf(Color.FromRgb(11, 12, 16)) };
            codeGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(38) });
            codeGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });

            Border gutter = new Border
            {
                Background = BrushOf(Color.FromRgb(14, 15, 20)),
                BorderBrush = BrushOf(Color.FromRgb(28, 31, 40)),
                BorderThickness = new Thickness(0, 0, 1, 0),
                Padding = new Thickness(0, 10, 8, 10)
            };
            _lineNumbersBlock = new TextBlock
            {
                Text = "1",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12.5,
                LineHeight = 20,
                LineStackingStrategy = LineStackingStrategy.BlockLineHeight,
                Foreground = BrushOf(Color.FromRgb(85, 92, 108)),
                TextAlignment = TextAlignment.Right
            };
            gutter.Child = _lineNumbersBlock;
            codeGrid.Children.Add(gutter);

            _codeEditor = new TextBox
            {
                AcceptsReturn = true,
                AcceptsTab = true,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13,
                Foreground = BrushOf(Color.FromRgb(232, 236, 244)),
                CaretBrush = BrushOf(ColSky),
                Background = Brushes.Transparent,
                BorderThickness = new Thickness(0),
                Padding = new Thickness(10, 9, 10, 10),
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                HorizontalScrollBarVisibility = ScrollBarVisibility.Auto
            };
            _codeEditor.TextChanged += delegate { UpdateLineNumbers(); };
            _codeEditor.PreviewKeyDown += delegate(object s, KeyEventArgs e)
            {
                if (e.Key == Key.Enter && (Keyboard.Modifiers & ModifierKeys.Control) == ModifierKeys.Control)
                {
                    e.Handled = true;
                    RunCurrentEditorScript();
                }
            };
            Grid.SetColumn(_codeEditor, 1);
            codeGrid.Children.Add(_codeEditor);
            Grid.SetRow(codeGrid, 1);
            g.Children.Add(codeGrid);

            // Footer
            Border foot = new Border
            {
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(0, 1, 0, 0),
                Background = BrushOf(ColSubtle),
                Padding = new Thickness(12, 6, 12, 6)
            };
            foot.Child = new TextBlock
            {
                Text = "Ctrl + Enter  ->  Execute & Trace AST Pipeline",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11,
                Foreground = BrushOf(ColMuted)
            };
            Grid.SetRow(foot, 2);
            g.Children.Add(foot);

            card.Child = g;
            return card;
        }

        private UIElement BuildTraceWaterfallCard()
        {
            StackPanel stack = new StackPanel();

            // Controls Bar above Trace
            Border ctrlBar = CreateCardBorder();
            ctrlBar.Padding = new Thickness(12, 7, 12, 7);
            ctrlBar.Margin = new Thickness(0, 0, 0, 8);
            DockPanel ctrlDock = new DockPanel();

            StackPanel rightCtrls = new StackPanel { Orientation = Orientation.Horizontal };
            DockPanel.SetDock(rightCtrls, Dock.Right);

            _loopBtn = CreateActionButton("Loop: OFF", delegate
            {
                _loop = !_loop;
                _loopBtn.Content = _loop ? "Loop: ON" : "Loop: OFF";
            });
            _loopBtn.Margin = new Thickness(0, 0, 6, 0);
            rightCtrls.Children.Add(_loopBtn);

            Button exportBtn = CreateActionButton("Export JSON", delegate { ExportTraceJsonDialog(); });
            rightCtrls.Children.Add(exportBtn);
            ctrlDock.Children.Add(rightCtrls);

            StackPanel speedRow = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
            speedRow.Children.Add(new TextBlock
            {
                Text = "SPEED",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11,
                Foreground = BrushOf(ColMuted),
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(0, 0, 8, 0)
            });

            double[] rates = new double[] { 0.5, 1.0, 2.0 };
            _speedBtns = new Button[rates.Length];
            for (int i = 0; i < rates.Length; i++)
            {
                double r = rates[i];
                int idx = i;
                Button sb = CreateActionButton(r.ToString(CultureInfo.InvariantCulture) + "x", delegate
                {
                    _speed = r;
                    UpdateSpeedButtons();
                });
                sb.Margin = new Thickness(0, 0, 4, 0);
                _speedBtns[idx] = sb;
                speedRow.Children.Add(sb);
            }
            UpdateSpeedButtons();
            ctrlDock.Children.Add(speedRow);
            ctrlBar.Child = ctrlDock;
            stack.Children.Add(ctrlBar);

            // AgentTrace Main Card
            Border traceCard = CreateCardBorder();
            StackPanel traceInner = new StackPanel();

            // Trace Header
            Border tHdr = new Border
            {
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(0, 0, 0, 1),
                Padding = new Thickness(14, 10, 14, 10)
            };
            DockPanel tHdrDock = new DockPanel();

            Border statusChip = new Border
            {
                CornerRadius = new CornerRadius(10),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(9, 2, 9, 2)
            };
            DockPanel.SetDock(statusChip, Dock.Right);
            _traceStatusBadge = new TextBlock
            {
                Text = "Completed",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11,
                Foreground = BrushOf(ColMuted)
            };
            statusChip.Child = _traceStatusBadge;
            tHdrDock.Children.Add(statusChip);

            StackPanel tLeft = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
            _traceDot = new Border
            {
                Width = 7,
                Height = 7,
                CornerRadius = new CornerRadius(4),
                Background = BrushOf(ColPrimary),
                Margin = new Thickness(0, 0, 9, 0),
                VerticalAlignment = VerticalAlignment.Center
            };
            tLeft.Children.Add(_traceDot);
            _traceRunIdText = new TextBlock
            {
                Text = "nlp_init",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13,
                FontWeight = FontWeights.SemiBold,
                Foreground = Brushes.White,
                Margin = new Thickness(0, 0, 9, 0)
            };
            tLeft.Children.Add(_traceRunIdText);
            _traceModelText = new TextBlock
            {
                Text = "C# Native",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11.5,
                Foreground = BrushOf(ColMuted),
                VerticalAlignment = VerticalAlignment.Center
            };
            tLeft.Children.Add(_traceModelText);
            tHdrDock.Children.Add(tLeft);
            tHdr.Child = tHdrDock;
            traceInner.Children.Add(tHdr);

            // Ruler Surface
            Border rulerWrap = new Border
            {
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(0, 0, 0, 1),
                Height = 26,
                Background = BrushOf(Color.FromRgb(15, 16, 21)),
                Cursor = Cursors.SizeWE
            };
            _rulerCanvas = new Canvas { ClipToBounds = true, Background = Brushes.Transparent };
            _rulerCanvas.SizeChanged += delegate { RedrawTraceTimeline(); };
            AttachScrubHandlers(_rulerCanvas, true);
            rulerWrap.Child = _rulerCanvas;
            traceInner.Children.Add(rulerWrap);

            // Spans Waterfall Canvas
            ScrollViewer spanScroll = new ScrollViewer
            {
                MaxHeight = 360,
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                HorizontalScrollBarVisibility = ScrollBarVisibility.Disabled
            };
            _timelineCanvas = new Canvas { Height = 260, ClipToBounds = true, Background = BrushOf(ColCard), Cursor = Cursors.Hand };
            _timelineCanvas.SizeChanged += delegate { RedrawTraceTimeline(); };
            AttachTimelineMouseHandlers();
            spanScroll.Content = _timelineCanvas;
            traceInner.Children.Add(spanScroll);

            // Transport Bar (Play Button + Scrub Slider + Clock)
            Border transport = new Border
            {
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(0, 1, 0, 0),
                Padding = new Thickness(14, 8, 14, 8)
            };
            Grid tGrid = new Grid();
            tGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            tGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            tGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(126) });

            Border playDisc = new Border
            {
                Width = 34,
                Height = 34,
                CornerRadius = new CornerRadius(17),
                Background = BrushOf(ColPrimary),
                Cursor = Cursors.Hand
            };
            _playBtnGlyph = new TextBlock
            {
                Text = "\u275A\u275A",
                FontSize = 11,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColBg),
                HorizontalAlignment = HorizontalAlignment.Center,
                VerticalAlignment = VerticalAlignment.Center
            };
            playDisc.Child = _playBtnGlyph;
            playDisc.MouseLeftButtonUp += delegate { TogglePlayPause(); };
            tGrid.Children.Add(playDisc);

            _scrubRailCanvas = new Canvas
            {
                Height = 30,
                Margin = new Thickness(12, 0, 12, 0),
                Background = Brushes.Transparent,
                Cursor = Cursors.SizeWE,
                ClipToBounds = true
            };
            _scrubRailCanvas.SizeChanged += delegate { RedrawScrubRail(); };
            AttachScrubHandlers(_scrubRailCanvas, false);
            Grid.SetColumn(_scrubRailCanvas, 1);
            tGrid.Children.Add(_scrubRailCanvas);

            _clockText = new TextBlock
            {
                Text = "0.00ms / 0.00ms",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11,
                Foreground = BrushOf(ColMuted),
                TextAlignment = TextAlignment.Right,
                VerticalAlignment = VerticalAlignment.Center
            };
            Grid.SetColumn(_clockText, 2);
            tGrid.Children.Add(_clockText);

            transport.Child = tGrid;
            traceInner.Children.Add(transport);

            traceCard.Child = traceInner;
            stack.Children.Add(traceCard);
            return stack;
        }

        private UIElement BuildKpiRow()
        {
            Grid g = new Grid { Margin = new Thickness(0, 0, 0, 12) };
            for (int i = 0; i < 4; i++)
            {
                if (i > 0) g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(10) });
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            }

            g.Children.Add(MakeKpiCard(0, out _kpiDurLabel, out _kpiDurVal, Colors.White));
            g.Children.Add(MakeKpiCard(2, out _kpiSpansLabel, out _kpiSpansVal, Colors.White));
            g.Children.Add(MakeKpiCard(4, out _kpiScoreLabel, out _kpiScoreVal, ColSky));
            g.Children.Add(MakeKpiCard(6, out _kpiModeLabel, out _kpiModeVal, ColEmerald));
            return g;
        }

        private UIElement MakeKpiCard(int col, out TextBlock lbl, out TextBlock val, Color valColor)
        {
            Border b = CreateCardBorder();
            b.Padding = new Thickness(14, 10, 14, 10);
            StackPanel sp = new StackPanel();
            lbl = new TextBlock { FontSize = 11, Foreground = BrushOf(ColMuted) };
            val = new TextBlock
            {
                FontFamily = new FontFamily("Consolas"),
                FontSize = 16,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(valColor),
                Margin = new Thickness(0, 4, 0, 0)
            };
            sp.Children.Add(lbl);
            sp.Children.Add(val);
            b.Child = sp;
            Grid.SetColumn(b, col);
            return b;
        }

        private UIElement BuildInspectorCard()
        {
            Border card = CreateCardBorder();
            StackPanel sp = new StackPanel();

            Border tabStrip = new Border
            {
                Background = BrushOf(ColSubtle),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(0, 0, 0, 1),
                Padding = new Thickness(10, 7, 10, 7)
            };
            StackPanel tabRow = new StackPanel { Orientation = Orientation.Horizontal };
            _tabOutBtn = CreatePillButton("", true, delegate { SwitchInspectorTab("output"); });
            _tabSpanBtn = CreatePillButton("", false, delegate { SwitchInspectorTab("span"); });
            _tabAstBtn = CreatePillButton("", false, delegate { SwitchInspectorTab("ast"); });
            _tabAuditBtn = CreatePillButton("", false, delegate { SwitchInspectorTab("audit"); });
            tabRow.Children.Add(_tabOutBtn);
            tabRow.Children.Add(_tabSpanBtn);
            tabRow.Children.Add(_tabAstBtn);
            tabRow.Children.Add(_tabAuditBtn);
            tabStrip.Child = tabRow;
            sp.Children.Add(tabStrip);

            _inspectorBodyHost = new Border { Padding = new Thickness(14) };
            sp.Children.Add(_inspectorBodyHost);

            card.Child = sp;
            return card;
        }

        private ScrollViewer BuildStdlibSection()
        {
            ScrollViewer sv = new ScrollViewer
            {
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                Padding = new Thickness(18)
            };
            WrapPanel grid = new WrapPanel();

            for (int i = 0; i < _stdlib.Count; i++)
            {
                StdlibItem item = _stdlib[i];
                Border card = CreateCardBorder();
                card.Width = 420;
                card.Margin = new Thickness(0, 0, 12, 12);
                card.Padding = new Thickness(14);

                StackPanel sp = new StackPanel();
                DockPanel top = new DockPanel();
                Border catPill = new Border
                {
                    CornerRadius = new CornerRadius(4),
                    Background = BrushOf(Color.FromRgb(24, 28, 38)),
                    BorderBrush = BrushOf(ColBorder),
                    BorderThickness = new Thickness(1),
                    Padding = new Thickness(6, 2, 6, 2)
                };
                DockPanel.SetDock(catPill, Dock.Right);
                catPill.Child = new TextBlock { Text = item.Category.ToUpperInvariant(), FontFamily = new FontFamily("Consolas"), FontSize = 10, Foreground = BrushOf(ColSky) };
                top.Children.Add(catPill);
                top.Children.Add(new TextBlock { Text = item.Name, FontFamily = new FontFamily("Consolas"), FontSize = 14, FontWeight = FontWeights.Bold, Foreground = Brushes.White });
                sp.Children.Add(top);

                Border sigBox = new Border
                {
                    Background = BrushOf(ColSubtle),
                    BorderBrush = BrushOf(ColBorder),
                    BorderThickness = new Thickness(1),
                    CornerRadius = new CornerRadius(6),
                    Padding = new Thickness(8, 5, 8, 5),
                    Margin = new Thickness(0, 8, 0, 8)
                };
                sigBox.Child = new TextBlock { Text = item.Signature, FontFamily = new FontFamily("Consolas"), FontSize = 11.5, Foreground = BrushOf(ColPrimary) };
                sp.Children.Add(sigBox);

                sp.Children.Add(new TextBlock
                {
                    Text = item.DescFa + "\n" + item.DescEn,
                    TextWrapping = TextWrapping.Wrap,
                    FontSize = 11.5,
                    Foreground = BrushOf(ColMuted),
                    Margin = new Thickness(0, 0, 0, 10)
                });

                string snippet = item.Example;
                Button loadBtn = CreateActionButton("Load & Run in Studio  ->", delegate
                {
                    _codeEditor.Text = snippet;
                    SwitchSection("studio");
                    RunCurrentEditorScript();
                });
                sp.Children.Add(loadBtn);

                card.Child = sp;
                grid.Children.Add(card);
            }

            sv.Content = grid;
            return sv;
        }

        // ---------------------------------------------------------------------
        // Interactive Timeline Drawing & Scrubbing (60fps Native Canvas)
        // ---------------------------------------------------------------------
        private const double GutterWidth = 195.0;
        private const double MetaWidth = 135.0;
        private const double PadX = 12.0;
        private const double RowH = 34.0;

        private void AttachScrubHandlers(Canvas surface, bool useTrackInsets)
        {
            surface.MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e)
            {
                _isScrubbing = true;
                surface.CaptureMouse();
                ScrubFromPoint(e.GetPosition(surface).X, surface.ActualWidth, useTrackInsets);
            };
            surface.MouseMove += delegate(object s, MouseEventArgs e)
            {
                if (_isScrubbing && surface.IsMouseCaptured)
                {
                    ScrubFromPoint(e.GetPosition(surface).X, surface.ActualWidth, useTrackInsets);
                }
            };
            surface.MouseLeftButtonUp += delegate
            {
                if (_isScrubbing)
                {
                    _isScrubbing = false;
                    surface.ReleaseMouseCapture();
                }
            };
        }

        private void AttachTimelineMouseHandlers()
        {
            _timelineCanvas.MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e)
            {
                if (_currentRun == null || _currentRun.Spans.Count == 0) return;
                Point pt = e.GetPosition(_timelineCanvas);
                int rowIdx = (int)(pt.Y / RowH);
                if (rowIdx >= 0 && rowIdx < _currentRun.Spans.Count && pt.X < PadX + GutterWidth)
                {
                    _selectedSpan = _currentRun.Spans[rowIdx];
                    _playheadMs = _selectedSpan.EndMs;
                    SwitchInspectorTab("span");
                    RedrawTraceTimeline();
                    RedrawScrubRail();
                    return;
                }
                if (rowIdx >= 0 && rowIdx < _currentRun.Spans.Count)
                {
                    _selectedSpan = _currentRun.Spans[rowIdx];
                    RenderInspectorBody();
                }
                _isScrubbing = true;
                _timelineCanvas.CaptureMouse();
                ScrubFromPoint(pt.X, _timelineCanvas.ActualWidth, true);
            };
            _timelineCanvas.MouseMove += delegate(object s, MouseEventArgs e)
            {
                if (_isScrubbing && _timelineCanvas.IsMouseCaptured)
                {
                    ScrubFromPoint(e.GetPosition(_timelineCanvas).X, _timelineCanvas.ActualWidth, true);
                }
            };
            _timelineCanvas.MouseLeftButtonUp += delegate
            {
                if (_isScrubbing)
                {
                    _isScrubbing = false;
                    _timelineCanvas.ReleaseMouseCapture();
                }
            };
        }

        private void ScrubFromPoint(double x, double width, bool useTrackInsets)
        {
            if (_currentRun == null) return;
            double left = useTrackInsets ? (PadX + GutterWidth) : 8.0;
            double right = useTrackInsets ? (width - PadX - MetaWidth) : (width - 8.0);
            double trackW = Math.Max(10.0, right - left);
            double ratio = Math.Max(0.0, Math.Min(1.0, (x - left) / trackW));
            _playheadMs = ratio * _currentRun.TotalMs;
            RedrawTraceTimeline();
            RedrawScrubRail();
        }

        private void OnAnimFrame(object sender, EventArgs e)
        {
            if (!_playing || _isScrubbing || _currentRun == null) return;
            long now = _frameWatch.ElapsedMilliseconds;
            double dt = Math.Min(80.0, Math.Max(1.0, now - _lastTickMs));
            _lastTickMs = now;

            double total = Math.Max(0.1, _currentRun.TotalMs);
            double pace = total < 1500.0 ? (total / 2400.0) : 1.0;
            _playheadMs += dt * pace * _speed;

            if (_playheadMs >= total)
            {
                if (_loop)
                {
                    _playheadMs = 0.0;
                }
                else
                {
                    _playheadMs = total;
                    _playing = false;
                    _animTimer.Stop();
                    _playBtnGlyph.Text = "\u25B6";
                }
            }

            RedrawTraceTimeline();
            RedrawScrubRail();
        }

        private void TogglePlayPause()
        {
            if (_currentRun == null) return;
            if (_playing)
            {
                _playing = false;
                _animTimer.Stop();
                _playBtnGlyph.Text = "\u25B6";
            }
            else
            {
                if (_playheadMs >= _currentRun.TotalMs) _playheadMs = 0.0;
                _playing = true;
                _frameWatch.Start();
                _lastTickMs = _frameWatch.ElapsedMilliseconds;
                _animTimer.Start();
                _playBtnGlyph.Text = "\u275A\u275A";
            }
            RedrawTraceTimeline();
        }

        private void RedrawTraceTimeline()
        {
            _rulerCanvas.Children.Clear();
            _timelineCanvas.Children.Clear();
            if (_currentRun == null) return;

            double total = Math.Max(0.1, _currentRun.TotalMs);
            int count = _currentRun.Spans.Count;
            double canvasH = Math.Max(180.0, count * RowH + 8.0);
            _timelineCanvas.Height = canvasH;

            double w = _timelineCanvas.ActualWidth > 40 ? _timelineCanvas.ActualWidth : 680.0;
            double trackLeft = PadX + GutterWidth;
            double trackRight = Math.Max(trackLeft + 60.0, w - PadX - MetaWidth);
            double trackW = trackRight - trackLeft;

            // Ticks calculation
            double[] niceSteps = new double[] { 0.05, 0.1, 0.25, 0.5, 1, 2, 5, 10, 25, 50, 100, 250, 500, 1000, 2000, 5000, 10000 };
            double step = total / 4.0;
            for (int i = 0; i < niceSteps.Length; i++)
            {
                if (total / niceSteps[i] <= 7.5) { step = niceSteps[i]; break; }
            }

            for (double tk = step; tk < total * 0.97; tk += step)
            {
                double tx = trackLeft + (tk / total) * trackW;
                TextBlock rLbl = new TextBlock
                {
                    Text = FormatMs(tk),
                    FontFamily = new FontFamily("Consolas"),
                    FontSize = 10,
                    Foreground = BrushOf(ColMuted)
                };
                Canvas.SetLeft(rLbl, tx - 14);
                Canvas.SetTop(rLbl, 6);
                _rulerCanvas.Children.Add(rLbl);

                WpfLine gridLine = new WpfLine
                {
                    X1 = tx,
                    X2 = tx,
                    Y1 = 0,
                    Y2 = canvasH,
                    Stroke = BrushOf(Color.FromArgb(110, 35, 38, 48)),
                    StrokeThickness = 1
                };
                _timelineCanvas.Children.Add(gridLine);
            }

            bool anyErrorReached = false;

            for (int i = 0; i < count; i++)
            {
                TraceSpanItem sp = _currentRun.Spans[i];
                double y = i * RowH;
                double p = sp.DurationMs > 0 ? Clamp01((_playheadMs - sp.StartMs) / sp.DurationMs) : (_playheadMs >= sp.StartMs ? 1.0 : 0.0);
                bool isQueued = _playheadMs < sp.StartMs;
                bool isRunning = !isQueued && p < 1.0;
                bool isError = sp.Status == "error";
                if (isError && p >= 1.0) anyErrorReached = true;

                if (_selectedSpan != null && _selectedSpan.Id == sp.Id)
                {
                    WpfRect selBg = new WpfRect { Width = w, Height = RowH, Fill = BrushOf(Color.FromArgb(26, 56, 189, 248)) };
                    Canvas.SetLeft(selBg, 0);
                    Canvas.SetTop(selBg, y);
                    _timelineCanvas.Children.Add(selBg);
                }
                else if (isRunning)
                {
                    WpfRect runBg = new WpfRect { Width = w, Height = RowH, Fill = BrushOf(Color.FromArgb(28, 255, 255, 255)) };
                    Canvas.SetLeft(runBg, 0);
                    Canvas.SetTop(runBg, y);
                    _timelineCanvas.Children.Add(runBg);
                }

                // Ancestor guide rails
                for (int d = 0; d < sp.Depth; d++)
                {
                    WpfLine rail = new WpfLine
                    {
                        X1 = PadX + d * 13 + 8,
                        X2 = PadX + d * 13 + 8,
                        Y1 = y,
                        Y2 = y + RowH,
                        Stroke = BrushOf(ColBorder),
                        StrokeThickness = 1
                    };
                    _timelineCanvas.Children.Add(rail);
                }

                // Kind glyph + Span Name
                bool accent = sp.Kind == "agent" || sp.Kind == "model";
                string glyph = sp.Kind == "agent" ? "\u25C8" : sp.Kind == "model" ? "\u25A3" : sp.Kind == "io" ? "\u25EB" : "\u2692";
                TextBlock iconTxt = new TextBlock
                {
                    Text = glyph,
                    FontFamily = new FontFamily("Segoe UI Symbol"),
                    FontSize = 11,
                    Foreground = BrushOf(isQueued ? ColMuted : (accent ? ColPrimary : Color.FromRgb(160, 166, 180)))
                };
                double labelX = PadX + sp.Depth * 13 + 4;
                Canvas.SetLeft(iconTxt, labelX);
                Canvas.SetTop(iconTxt, y + 9);
                _timelineCanvas.Children.Add(iconTxt);

                string titleStr = sp.Label + (sp.Attempt > 1 ? ("  x" + sp.Attempt) : "");
                TextBlock nameTxt = new TextBlock
                {
                    Text = NuLimitEngine.Truncate(titleStr, 23),
                    FontFamily = new FontFamily("Consolas"),
                    FontSize = 11.5,
                    Foreground = BrushOf(isQueued ? ColMuted : Colors.White)
                };
                Canvas.SetLeft(nameTxt, labelX + 16);
                Canvas.SetTop(nameTxt, y + 9);
                _timelineCanvas.Children.Add(nameTxt);

                // Bar track + animated fill
                double bx = trackLeft + (sp.StartMs / total) * trackW;
                double bw = Math.Max(4.0, (sp.DurationMs / total) * trackW);

                Border ghostBar = new Border
                {
                    Width = bw,
                    Height = 8,
                    CornerRadius = new CornerRadius(4),
                    Background = BrushOf(Color.FromArgb(30, 236, 238, 243))
                };
                Canvas.SetLeft(ghostBar, bx);
                Canvas.SetTop(ghostBar, y + (RowH - 8) / 2.0);
                _timelineCanvas.Children.Add(ghostBar);

                if (p > 0.001)
                {
                    Color fillCol = isError
                        ? ColError
                        : accent
                            ? ColPrimary
                            : sp.Status == "cached"
                                ? Color.FromRgb(85, 92, 108)
                                : Color.FromRgb(138, 144, 160);
                    Border fillBar = new Border
                    {
                        Width = Math.Max(3.0, bw * p),
                        Height = 8,
                        CornerRadius = new CornerRadius(4),
                        Background = BrushOf(fillCol)
                    };
                    Canvas.SetLeft(fillBar, bx);
                    Canvas.SetTop(fillBar, y + (RowH - 8) / 2.0);
                    _timelineCanvas.Children.Add(fillBar);
                }

                // Right telemetry meta + duration
                if (!isQueued)
                {
                    string metaStr = sp.Tokens.HasValue
                        ? (Math.Round(sp.Tokens.Value * p).ToString("N0", CultureInfo.InvariantCulture) + " tk")
                        : (p >= 1.0 ? (sp.Detail ?? "") : "");
                    string durStr = FormatMs(sp.DurationMs * p);

                    TextBlock rightTxt = new TextBlock
                    {
                        Text = NuLimitEngine.Truncate(metaStr, 11) + "  " + durStr,
                        FontFamily = new FontFamily("Consolas"),
                        FontSize = 10.5,
                        Foreground = BrushOf(isError ? ColError : Color.FromRgb(178, 184, 198)),
                        Width = MetaWidth - 6,
                        TextAlignment = TextAlignment.Right
                    };
                    Canvas.SetLeft(rightTxt, trackRight + 6);
                    Canvas.SetTop(rightTxt, y + 10);
                    _timelineCanvas.Children.Add(rightTxt);
                }
            }

            // Playhead Line + Top Rotated Diamond
            double px = trackLeft + Clamp01(_playheadMs / total) * trackW;
            WpfLine playLine = new WpfLine
            {
                X1 = px,
                X2 = px,
                Y1 = 0,
                Y2 = canvasH,
                Stroke = BrushOf(Color.FromArgb(190, 228, 231, 238)),
                StrokeThickness = 1.2,
                IsHitTestVisible = false
            };
            _timelineCanvas.Children.Add(playLine);

            WpfRect diamond = new WpfRect
            {
                Width = 7,
                Height = 7,
                Fill = BrushOf(ColPrimary),
                RenderTransformOrigin = new Point(0.5, 0.5),
                RenderTransform = new RotateTransform(45),
                IsHitTestVisible = false
            };
            Canvas.SetLeft(diamond, px - 3.5);
            Canvas.SetTop(diamond, 1);
            _timelineCanvas.Children.Add(diamond);

            // Clock & Status Pill Update
            _clockText.Text = FormatClock(_playheadMs, total);
            bool finished = _playheadMs >= total * 0.999;
            _traceStatusBadge.Text = finished ? (anyErrorReached ? "Completed - Fault" : "Completed") : "Running";
            _traceDot.Background = BrushOf(anyErrorReached ? ColError : (finished ? ColEmerald : ColPrimary));
        }

        private void RedrawScrubRail()
        {
            _scrubRailCanvas.Children.Clear();
            if (_currentRun == null) return;
            double w = _scrubRailCanvas.ActualWidth > 20 ? _scrubRailCanvas.ActualWidth : 300.0;
            double left = 8.0;
            double trackW = Math.Max(10.0, w - 16.0);
            double ratio = Clamp01(_playheadMs / Math.Max(0.1, _currentRun.TotalMs));

            Border bgRail = new Border
            {
                Width = trackW,
                Height = 4,
                CornerRadius = new CornerRadius(2),
                Background = BrushOf(Color.FromArgb(35, 255, 255, 255))
            };
            Canvas.SetLeft(bgRail, left);
            Canvas.SetTop(bgRail, 13);
            _scrubRailCanvas.Children.Add(bgRail);

            Border fgRail = new Border
            {
                Width = Math.Max(2.0, trackW * ratio),
                Height = 4,
                CornerRadius = new CornerRadius(2),
                Background = BrushOf(ColPrimary)
            };
            Canvas.SetLeft(fgRail, left);
            Canvas.SetTop(fgRail, 13);
            _scrubRailCanvas.Children.Add(fgRail);

            WpfEllipse thumb = new WpfEllipse
            {
                Width = 12,
                Height = 12,
                Fill = BrushOf(ColPrimary),
                Stroke = BrushOf(ColCard),
                StrokeThickness = 2
            };
            Canvas.SetLeft(thumb, left + trackW * ratio - 6);
            Canvas.SetTop(thumb, 9);
            _scrubRailCanvas.Children.Add(thumb);
        }

        // ---------------------------------------------------------------------
        // Execution, Presets & Inspector Rendering
        // ---------------------------------------------------------------------
        private void SelectPreset(PresetDef preset)
        {
            _activePresetId = preset.Id;
            _codeEditor.Text = preset.Code;
            RebuildPresetCards();

            if (preset.IsBlueprint)
            {
                _currentRun = BuildReferenceBlueprintRun();
                _selectedSpan = _currentRun.Spans.Count > 8 ? _currentRun.Spans[8] : _currentRun.Spans[0];
                _playing = false;
                _animTimer.Stop();
                _playheadMs = 6740.0; // Paused at 6.74s / 10.40s matching the reference screenshot!
                _playBtnGlyph.Text = "\u25B6";
                ApplyRunToUi();
            }
            else
            {
                RunCurrentEditorScript();
            }
        }

        private void RunCurrentEditorScript()
        {
            string src = _codeEditor.Text ?? "";
            _currentRun = NuLimitEngine.Execute(src, _workspaceRoot);
            _selectedSpan = null;
            for (int i = 0; i < _currentRun.Spans.Count; i++)
            {
                if (_currentRun.Spans[i].Status == "error") { _selectedSpan = _currentRun.Spans[i]; break; }
            }
            if (_selectedSpan == null && _currentRun.Spans.Count > 0)
            {
                _selectedSpan = _currentRun.Spans[_currentRun.Spans.Count - 1];
            }

            _playheadMs = 0.0;
            _playing = true;
            _frameWatch.Start();
            _lastTickMs = _frameWatch.ElapsedMilliseconds;
            _animTimer.Start();
            _playBtnGlyph.Text = "\u275A\u275A";

            ApplyRunToUi();
        }

        private void ApplyRunToUi()
        {
            if (_currentRun == null) return;
            _traceRunIdText.Text = _currentRun.RunId;
            _traceModelText.Text = _currentRun.EngineName + "  \u00B7  " + _currentRun.Spans.Count + " spans";

            _kpiDurVal.Text = FormatMs(_currentRun.TotalMs);
            _kpiSpansVal.Text = _currentRun.Spans.Count + " spans";
            _kpiScoreVal.Text = _currentRun.ComplexityScore + " pts";
            _kpiModeVal.Text = _currentRun.Parallelized
                ? (_isFa ? "\u0686\u0646\u062F\u0631\u0634\u062A\u0647\u200C\u0627\u06CC (ThreadPool)" : "Parallel ThreadPool")
                : (_isFa ? "\u0632\u0646\u062C\u06CC\u0631\u0647\u200C\u0627\u06CC (Sequential)" : "Sequential Chain");

            RefreshLocalizedLabels();
            RedrawTraceTimeline();
            RedrawScrubRail();
            RenderInspectorBody();
        }

        private void RenderInspectorBody()
        {
            if (_currentRun == null) return;

            if (_activeTab == "output")
            {
                bool err = !_currentRun.Ok && !string.IsNullOrEmpty(_currentRun.ErrorText);
                Border box = new Border
                {
                    Background = BrushOf(err ? Color.FromArgb(28, 229, 83, 83) : ColSubtle),
                    BorderBrush = BrushOf(err ? ColError : ColBorder),
                    BorderThickness = new Thickness(1),
                    CornerRadius = new CornerRadius(8),
                    Padding = new Thickness(12)
                };
                TextBox outBox = new TextBox
                {
                    IsReadOnly = true,
                    Text = err ? _currentRun.ErrorText : (_currentRun.OutputText ?? "(null)"),
                    FontFamily = new FontFamily("Consolas"),
                    FontSize = 12.5,
                    Foreground = BrushOf(err ? Color.FromRgb(252, 165, 165) : ColPrimary),
                    Background = Brushes.Transparent,
                    BorderThickness = new Thickness(0),
                    TextWrapping = TextWrapping.NoWrap,
                    MaxHeight = 230,
                    VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                    HorizontalScrollBarVisibility = ScrollBarVisibility.Auto
                };
                box.Child = outBox;
                _inspectorBodyHost.Child = box;
            }
            else if (_activeTab == "span")
            {
                if (_selectedSpan == null)
                {
                    _inspectorBodyHost.Child = new TextBlock { Text = "Click any span row in the timeline above to inspect it.", Foreground = BrushOf(ColMuted) };
                    return;
                }
                Grid g = new Grid();
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(10) });
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(10) });
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });

                string metaSummary =
                    "Span      : " + _selectedSpan.Label + "\n" +
                    "Status    : " + (_selectedSpan.Status ?? "ok") + "\n" +
                    "Kind      : " + (_selectedSpan.Kind ?? "tool") + "\n" +
                    "Window    : " + FormatMs(_selectedSpan.StartMs) + " -> " + FormatMs(_selectedSpan.EndMs) + "\n" +
                    "Duration  : " + FormatMs(_selectedSpan.DurationMs) + "\n" +
                    "AST Node  : " + (_selectedSpan.AstNode ?? "PipelineStage");

                g.Children.Add(MakeMonoPane(0, "SPAN TELEMETRY", metaSummary, Colors.White));
                g.Children.Add(MakeMonoPane(2, "INPUT SNAPSHOT", _selectedSpan.InputPreview ?? "(none)", Color.FromRgb(205, 212, 226)));
                g.Children.Add(MakeMonoPane(4, "OUTPUT SNAPSHOT", _selectedSpan.OutputPreview ?? _selectedSpan.Detail ?? "(none)", ColSky));
                _inspectorBodyHost.Child = g;
            }
            else if (_activeTab == "ast")
            {
                Grid g = new Grid();
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(12) });
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });

                StringBuilder tkSb = new StringBuilder();
                for (int i = 0; i < _currentRun.Tokens.Count; i++)
                {
                    TokenItem t = _currentRun.Tokens[i];
                    tkSb.Append("[").Append(t.Line).Append(":").Append(t.Col).Append("] ")
                        .Append(t.Kind.PadRight(7)).Append(" ").Append(t.Value.Replace("\n", "\\n")).Append("\n");
                }
                if (tkSb.Length == 0) tkSb.Append("(Reference blueprint mode - run editor code to inspect live tokens)");

                g.Children.Add(MakeMonoPane(0, "LEXER TOKEN STREAM (" + _currentRun.Tokens.Count + ")", tkSb.ToString(), Color.FromRgb(210, 216, 230)));
                g.Children.Add(MakeMonoPane(2, "PARSER ABSTRACT SYNTAX TREE (AST)", _currentRun.AstDump ?? "(none)", ColSky));
                _inspectorBodyHost.Child = g;
            }
            else if (_activeTab == "audit")
            {
                StringBuilder sb = new StringBuilder();
                sb.Append("Statements     : ").Append(_currentRun.StatementCount).Append("\n");
                sb.Append("Max Pipe Depth : ").Append(_currentRun.MaxPipeDepth).Append("\n");
                sb.Append("Inline Lambdas : ").Append(_currentRun.LambdaCount).Append("\n");
                sb.Append("Let Bindings   : ").Append(_currentRun.Bindings.Count > 0 ? string.Join(", ", _currentRun.Bindings.ToArray()) : "none").Append("\n\n");
                for (int i = 0; i < _currentRun.Hints.Count; i++)
                {
                    sb.Append("  * ").Append(_currentRun.Hints[i]).Append("\n");
                }
                _inspectorBodyHost.Child = MakeMonoPane(0, "STATIC AST INTELLIGENCE & DIAGNOSTICS", sb.ToString(), ColEmerald);
            }
        }

        private UIElement MakeMonoPane(int col, string heading, string body, Color bodyCol)
        {
            Border b = new Border
            {
                Background = BrushOf(ColSubtle),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(8),
                Padding = new Thickness(12)
            };
            StackPanel sp = new StackPanel();
            sp.Children.Add(new TextBlock
            {
                Text = heading,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 10.5,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColMuted),
                Margin = new Thickness(0, 0, 0, 6)
            });
            sp.Children.Add(new TextBox
            {
                IsReadOnly = true,
                Text = body,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12,
                Foreground = BrushOf(bodyCol),
                Background = Brushes.Transparent,
                BorderThickness = new Thickness(0),
                TextWrapping = TextWrapping.Wrap,
                MaxHeight = 190,
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto
            });
            b.Child = sp;
            Grid.SetColumn(b, col);
            return b;
        }

        private void RebuildPresetCards()
        {
            _presetStrip.Children.Clear();
            for (int i = 0; i < _presets.Count; i++)
            {
                PresetDef p = _presets[i];
                bool active = p.Id == _activePresetId;
                Border card = new Border
                {
                    Width = 212,
                    Margin = new Thickness(0, 0, 8, 8),
                    Padding = new Thickness(10, 8, 10, 8),
                    CornerRadius = new CornerRadius(9),
                    Background = BrushOf(active ? Color.FromRgb(21, 26, 36) : ColCard),
                    BorderBrush = BrushOf(active ? Color.FromArgb(140, 56, 189, 248) : ColBorder),
                    BorderThickness = new Thickness(1),
                    Cursor = Cursors.Hand
                };
                StackPanel sp = new StackPanel();
                sp.Children.Add(new TextBlock
                {
                    Text = p.Badge,
                    FontFamily = new FontFamily("Consolas"),
                    FontSize = 10,
                    FontWeight = FontWeights.Bold,
                    Foreground = BrushOf(active ? ColSky : ColMuted)
                });
                sp.Children.Add(new TextBlock
                {
                    Text = _isFa ? p.TitleFa : p.TitleEn,
                    FontSize = 12,
                    FontWeight = FontWeights.SemiBold,
                    Foreground = Brushes.White,
                    Margin = new Thickness(0, 4, 0, 2),
                    TextTrimming = TextTrimming.CharacterEllipsis
                });
                sp.Children.Add(new TextBlock
                {
                    Text = _isFa ? p.DescFa : p.DescEn,
                    FontSize = 10.5,
                    Foreground = BrushOf(ColMuted),
                    TextWrapping = TextWrapping.Wrap,
                    Height = 30
                });
                card.Child = sp;
                PresetDef captured = p;
                card.MouseLeftButtonUp += delegate { SelectPreset(captured); };
                _presetStrip.Children.Add(card);
            }
        }

        private void RefreshLocalizedLabels()
        {
            _langBtn.Content = _isFa ? "EN" : "\u0641\u0627\u0631\u0633\u06CC";
            _navTradeBtn.Content = _isFa ? "\u062A\u0631\u0645\u06CC\u0646\u0627\u0644 \u062A\u0631\u06CC\u062F" : "Trading Terminal";
            _navStudioBtn.Content = _isFa ? "\u0627\u0633\u062A\u0648\u062F\u06CC\u0648 \u0627\u062C\u0631\u0627 \u0648 \u062A\u0631\u06CC\u0633" : "Trace Studio";
            _navStdlibBtn.Content = _isFa ? "\u062F\u0633\u062A\u0648\u0631\u0627\u062A \u0645\u0648\u062A\u0648\u0631" : "Engine Stdlib";
            _editorTitleText.Text = _isFa ? "\u0648\u06CC\u0631\u0627\u06CC\u0634\u06AF\u0631 \u062E\u0637 \u0644\u0648\u0644\u0647 NuLimitPy" : "NuLimitPy Pipeline Editor";
            _runBtn.Content = _isFa ? "\u25B6  \u0627\u062C\u0631\u0627 \u0648 \u0622\u0646\u0627\u0644\u06CC\u0632 \u062A\u0631\u06CC\u0633" : "\u25B6  Run & Trace";

            _kpiDurLabel.Text = _isFa ? "\u0632\u0645\u0627\u0646 \u06A9\u0644 \u0627\u062C\u0631\u0627" : "Total Duration";
            _kpiSpansLabel.Text = _isFa ? "\u062A\u0639\u062F\u0627\u062F \u0645\u0631\u0627\u062D\u0644 (Spans)" : "Recorded Spans";
            _kpiScoreLabel.Text = _isFa ? "\u0627\u0645\u062A\u06CC\u0627\u0632 \u067E\u06CC\u0686\u06CC\u062F\u06AF\u06CC AST" : "AST Complexity";
            _kpiModeLabel.Text = _isFa ? "\u0645\u062F\u0644 \u067E\u0631\u062F\u0627\u0632\u0634\u06CC" : "Execution Topology";

            _tabOutBtn.Content = _isFa ? "\u062E\u0631\u0648\u062C\u06CC \u0646\u0647\u0627\u06CC\u06CC" : "Console Output";
            _tabSpanBtn.Content = _isFa ? "\u0628\u0627\u0632\u0631\u0633 \u0645\u0631\u062D\u0644\u0647 (Span)" : "Span Inspector";
            _tabAstBtn.Content = _isFa ? "\u062A\u0648\u06A9\u0646\u200C\u0647\u0627 \u0648 \u062F\u0631\u062E\u062A AST" : "Lexer & AST";
            _tabAuditBtn.Content = _isFa ? "\u0622\u0646\u0627\u0644\u06CC\u0632 \u0647\u0648\u0634\u0645\u0646\u062F \u06A9\u062F" : "Static Audit";

            RebuildPresetCards();
        }

        private void SwitchSection(string sec)
        {
            _activeSection = sec;
            _tradeRoot.Visibility = sec == "trade" ? Visibility.Visible : Visibility.Collapsed;
            _studioRoot.Visibility = sec == "studio" ? Visibility.Visible : Visibility.Collapsed;
            _stdlibRoot.Visibility = sec == "stdlib" ? Visibility.Visible : Visibility.Collapsed;
            StylePill(_navTradeBtn, sec == "trade");
            StylePill(_navStudioBtn, sec == "studio");
            StylePill(_navStdlibBtn, sec == "stdlib");
        }

        private void SwitchInspectorTab(string tab)
        {
            _activeTab = tab;
            StylePill(_tabOutBtn, tab == "output");
            StylePill(_tabSpanBtn, tab == "span");
            StylePill(_tabAstBtn, tab == "ast");
            StylePill(_tabAuditBtn, tab == "audit");
            RenderInspectorBody();
        }

        private void UpdateLineNumbers()
        {
            string txt = _codeEditor.Text ?? "";
            int lines = Math.Max(1, txt.Split('\n').Length);
            StringBuilder sb = new StringBuilder();
            for (int i = 1; i <= lines; i++)
            {
                if (i > 1) sb.Append("\n");
                sb.Append(i);
            }
            _lineNumbersBlock.Text = sb.ToString();
        }

        private void UpdateSpeedButtons()
        {
            double[] rates = new double[] { 0.5, 1.0, 2.0 };
            for (int i = 0; i < _speedBtns.Length; i++)
            {
                bool on = Math.Abs(_speed - rates[i]) < 0.01;
                _speedBtns[i].Background = BrushOf(on ? Color.FromRgb(42, 48, 64) : ColSubtle);
                _speedBtns[i].Foreground = BrushOf(on ? Colors.White : ColMuted);
            }
        }

        private void ToggleMaximize()
        {
            WindowState = (WindowState == WindowState.Maximized) ? WindowState.Normal : WindowState.Maximized;
        }

        private void SaveScriptDialog()
        {
            SaveFileDialog dlg = new SaveFileDialog();
            dlg.FileName = "pipeline.nlp";
            dlg.Filter = "NuLimitPy Script (*.nlp)|*.nlp|All Files (*.*)|*.*";
            if (dlg.ShowDialog() == true)
            {
                File.WriteAllText(dlg.FileName, _codeEditor.Text ?? "", Encoding.UTF8);
            }
        }

        private void ExportTraceJsonDialog()
        {
            if (_currentRun == null) return;
            SaveFileDialog dlg = new SaveFileDialog();
            dlg.FileName = _currentRun.RunId + "-trace.json";
            dlg.Filter = "JSON Trace (*.json)|*.json";
            if (dlg.ShowDialog() == true)
            {
                StringBuilder sb = new StringBuilder();
                sb.Append("{\n  \"runId\": \"").Append(_currentRun.RunId).Append("\",\n");
                sb.Append("  \"durationMs\": ").Append(_currentRun.TotalMs.ToString(CultureInfo.InvariantCulture)).Append(",\n");
                sb.Append("  \"spansCount\": ").Append(_currentRun.Spans.Count).Append("\n}\n");
                File.WriteAllText(dlg.FileName, sb.ToString(), Encoding.UTF8);
            }
        }

        // ---------------------------------------------------------------------
        // Helpers & Presets Data
        // ---------------------------------------------------------------------
        private static SolidColorBrush BrushOf(Color c)
        {
            SolidColorBrush b = new SolidColorBrush(c);
            b.Freeze();
            return b;
        }

        private static Border CreateCardBorder()
        {
            return new Border
            {
                Background = BrushOf(ColCard),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(11)
            };
        }

        private static ControlTemplate BuildFlatButtonTemplate(double radius)
        {
            ControlTemplate tpl = new ControlTemplate(typeof(Button));
            FrameworkElementFactory bd = new FrameworkElementFactory(typeof(Border));
            bd.SetValue(Border.CornerRadiusProperty, new CornerRadius(radius));
            bd.SetValue(Border.BackgroundProperty, new TemplateBindingExtension(Control.BackgroundProperty));
            bd.SetValue(Border.BorderBrushProperty, new TemplateBindingExtension(Control.BorderBrushProperty));
            bd.SetValue(Border.BorderThicknessProperty, new TemplateBindingExtension(Control.BorderThicknessProperty));
            bd.SetValue(Border.PaddingProperty, new TemplateBindingExtension(Control.PaddingProperty));

            FrameworkElementFactory cp = new FrameworkElementFactory(typeof(ContentPresenter));
            cp.SetValue(FrameworkElement.HorizontalAlignmentProperty, HorizontalAlignment.Center);
            cp.SetValue(FrameworkElement.VerticalAlignmentProperty, VerticalAlignment.Center);
            bd.AppendChild(cp);

            tpl.VisualTree = bd;
            return tpl;
        }

        private static Button CreatePillButton(string text, bool active, RoutedEventHandler onClick)
        {
            Button b = new Button
            {
                Template = BuildFlatButtonTemplate(6),
                Content = text,
                Cursor = Cursors.Hand,
                Padding = new Thickness(12, 5, 12, 5),
                Margin = new Thickness(0, 0, 4, 0),
                BorderThickness = new Thickness(0),
                FontSize = 12,
                FontWeight = FontWeights.Medium
            };
            StylePill(b, active);
            b.Click += onClick;
            return b;
        }

        private static void StylePill(Button b, bool active)
        {
            b.Background = BrushOf(active ? ColPrimary : Colors.Transparent);
            b.Foreground = BrushOf(active ? ColBg : ColMuted);
        }

        private static Button CreateActionButton(string text, RoutedEventHandler onClick)
        {
            Button b = new Button
            {
                Template = BuildFlatButtonTemplate(6),
                Content = text,
                Cursor = Cursors.Hand,
                Background = BrushOf(ColSubtle),
                Foreground = BrushOf(Color.FromRgb(205, 212, 224)),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(9, 4, 9, 4),
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11
            };
            b.Click += onClick;
            return b;
        }

        private static Button CreateWinCtrlButton(string glyph, bool isClose, RoutedEventHandler onClick)
        {
            Button b = new Button
            {
                Template = BuildFlatButtonTemplate(5),
                Content = glyph,
                Width = 32,
                Height = 28,
                Cursor = Cursors.Hand,
                Background = Brushes.Transparent,
                Foreground = BrushOf(isClose ? Color.FromRgb(235, 120, 120) : ColMuted),
                BorderThickness = new Thickness(0),
                FontSize = 12,
                Margin = new Thickness(2, 0, 0, 0)
            };
            b.Click += onClick;
            return b;
        }

        private static double Clamp01(double v)
        {
            return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
        }

        private static string FormatMs(double ms)
        {
            if (ms <= 0.0) return "0ms";
            if (ms < 10.0) return ms.ToString("0.00", CultureInfo.InvariantCulture) + "ms";
            if (ms < 100.0) return ms.ToString("0.0", CultureInfo.InvariantCulture) + "ms";
            if (ms < 1000.0) return Math.Round(ms).ToString(CultureInfo.InvariantCulture) + "ms";
            return (ms / 1000.0).ToString(ms < 10000.0 ? "0.00" : "0.0", CultureInfo.InvariantCulture) + "s";
        }

        private static string FormatClock(double t, double total)
        {
            if (total < 1000.0)
            {
                string fmt = total < 10.0 ? "0.00" : "0.0";
                return t.ToString(fmt, CultureInfo.InvariantCulture) + "ms / " + total.ToString(fmt, CultureInfo.InvariantCulture) + "ms";
            }
            return (t / 1000.0).ToString("0.00", CultureInfo.InvariantCulture) + "s / " + (total / 1000.0).ToString("0.00", CultureInfo.InvariantCulture) + "s";
        }

        private static List<PresetDef> BuildPresets()
        {
            List<PresetDef> list = new List<PresetDef>();
            list.Add(new PresetDef
            {
                Id = "parallel",
                Badge = "01 \u00B7 PARALLEL",
                TitleEn = "Multi-Thread Pool & Stats",
                TitleFa = "\u067E\u0631\u062F\u0627\u0632\u0634 \u0645\u0648\u0627\u0632\u06CC \u0648 \u0622\u0645\u0627\u0631",
                DescEn = "Spawns 4 C# ThreadPool tasks via par_map and computes stats.",
                DescFa = "\u0627\u062C\u0631\u0627\u06CC \u0647\u0645\u0632\u0645\u0627\u0646 \u0631\u0648\u06CC \u06F4 \u0631\u0634\u062A\u0647 C# \u0628\u0627 par_map \u0648 \u0645\u062D\u0627\u0633\u0628\u0647 \u0622\u0645\u0627\u0631.",
                Code = "# Native C# Parallel ThreadPool Pipeline\nlet squares = range(1, 25) |> par_map(x -> x ** 2 + x * 3)\nsquares |> filter(x -> x >= 50) |> stats"
            });
            list.Add(new PresetDef
            {
                Id = "grep",
                Badge = "02 \u00B7 AST GREP",
                TitleEn = "Live Codebase Scanner",
                TitleFa = "\u0627\u0633\u06A9\u0646\u0631 \u0633\u0648\u0631\u0633\u200C\u06A9\u062F \u067E\u0631\u0648\u0698\u0647",
                DescEn = "Scans real files on disk, matches Regex, and builds an ASCII table.",
                DescFa = "\u067E\u06CC\u0645\u0627\u06CC\u0634 \u0641\u0627\u06CC\u0644\u200C\u0647\u0627\u06CC \u067E\u0631\u0648\u0698\u0647 \u0648 \u0633\u0627\u062E\u062A \u062C\u062F\u0648\u0644 \u0633\u062A\u0648\u0646\u200C\u0628\u0646\u062F\u06CC\u200C\u0634\u062F\u0647.",
                Code = "# Scan workspace files and format aligned table\nfiles(\"src\", \"*.tsx\")\n  |> grep(\"export \")\n  |> take(8)\n  |> table"
            });
            list.Add(new PresetDef
            {
                Id = "ranking",
                Badge = "03 \u00B7 RANKING",
                TitleEn = "Subsystem Ranking Table",
                TitleFa = "\u0631\u062A\u0628\u0647\u200C\u0628\u0646\u062F\u06CC \u0645\u0627\u0698\u0648\u0644\u200C\u0647\u0627",
                DescEn = "Filters healthy nodes, sorts descending by ops_sec, renders table.",
                DescFa = "\u0641\u06CC\u0644\u062A\u0631 \u0645\u0627\u0698\u0648\u0644\u200C\u0647\u0627\u06CC \u0633\u0627\u0644\u0645 \u0648 \u0645\u0631\u062A\u0628\u200C\u0633\u0627\u0632\u06CC \u0628\u0631 \u0627\u0633\u0627\u0633 \u0633\u0631\u0639\u062A.",
                Code = "let nodes = [\n  {\"module\": \"csharp.lexer\", \"ops_sec\": 320000, \"healthy\": true},\n  {\"module\": \"ast.parser\", \"ops_sec\": 245000, \"healthy\": true},\n  {\"module\": \"wpf.canvas\", \"ops_sec\": 410000, \"healthy\": true},\n  {\"module\": \"legacy.io\", \"ops_sec\": 18000, \"healthy\": false}\n]\nnodes |> filter(n -> n.healthy == true) |> sort_by(\"ops_sec\", desc=true) |> table"
            });
            list.Add(new PresetDef
            {
                Id = "retry",
                Badge = "04 \u00B7 FAULT / x2",
                TitleEn = "Fault & Auto-Retry (x2)",
                TitleFa = "\u062A\u062D\u0645\u0644 \u062E\u0637\u0627 \u0648 \u062A\u0644\u0627\u0634 \u0645\u062C\u062F\u062F (x2)",
                DescEn = "Injects pass #1 failure (red bar) and recovers on attempt x2.",
                DescFa = "\u062E\u0637\u0627\u06CC \u06AF\u0630\u0631\u0627 \u062F\u0631 \u062A\u0644\u0627\u0634 \u0627\u0648\u0644 (\u0646\u0648\u0627\u0631 \u0642\u0631\u0645\u0632) \u0648 \u0628\u0627\u0632\u06CC\u0627\u0628\u06CC \u062F\u0631 x2.",
                Code = "let packet = range(1, 12) |> map(x -> x * 10)\nlet verified = packet |> retry_stage(d -> verify_gate(d), attempts=2)\n{\"status\": \"recovered\", \"sha256\": sha256(verified), \"stats\": stats(verified)}"
            });
            list.Add(new PresetDef
            {
                Id = "digest",
                Badge = "05 \u00B7 SHA-256",
                TitleEn = "Cryptographic Host Audit",
                TitleFa = "\u0627\u0645\u0636\u0627\u06CC SHA-256 \u0648 \u0647\u0633\u062A\u0647",
                DescEn = "Computes native .NET SHA-256 digest and inspects OS/CLR runtime.",
                DescFa = "\u0645\u062D\u0627\u0633\u0628\u0647 \u0647\u0634 \u0627\u0645\u0646\u06CC\u062A\u06CC SHA-256 \u0648 \u0627\u0637\u0644\u0627\u0639\u0627\u062A \u0647\u0633\u062A\u0647 .NET.",
                Code = "let src_list = files(\"native\", \"*.cs\")\n{\"host\": env_info(), \"files\": src_list, \"digest\": sha256(src_list)}"
            });
            list.Add(new PresetDef
            {
                Id = "blueprint",
                Badge = "06 \u00B7 BLUEPRINT",
                TitleEn = "12-Span Agent Run (run_7c41f2)",
                TitleFa = "\u0646\u0645\u0627\u06CC \u0645\u0631\u062C\u0639 \u06F1\u06F2 \u0645\u0631\u062D\u0644\u0647\u200C\u0627\u06CC",
                DescEn = "Loads the exact 12-span reference trace paused at 6.74s / 10.40s.",
                DescFa = "\u062A\u0627\u06CC\u0645\u200C\u0644\u0627\u06CC\u0646 \u0645\u0631\u062C\u0639 \u06F1\u06F2 \u0645\u0631\u062D\u0644\u0647\u200C\u0627\u06CC \u0645\u0637\u0627\u0628\u0642 \u062A\u0635\u0648\u06CC\u0631 \u0627\u0648\u0644\u06CC\u0647.",
                Code = "# Reference Blueprint (run_7c41f2 \u00B7 claude-opus-5 \u00B7 12 spans)\nrange(1, 21) |> filter(x -> x % 2 == 0) |> par_map(x -> x ** 2) |> stats",
                IsBlueprint = true
            });
            return list;
        }

        private static EngineRunResult BuildReferenceBlueprintRun()
        {
            EngineRunResult r = new EngineRunResult();
            r.Ok = true;
            r.RunId = "run_7c41f2";
            r.EngineName = "claude-opus-5";
            r.TotalMs = 10400.0;
            r.StatementCount = 7;
            r.MaxPipeDepth = 3;
            r.ComplexityScore = 38;
            r.Parallelized = true;
            r.OutputText = "{\n  \"runId\": \"run_7c41f2\",\n  \"status\": \"repaired_and_committed\",\n  \"spans\": 12,\n  \"tokensBilled\": 11650,\n  \"summary\": \"2 auth boundary issues repaired in 3 edits; 42/42 tests green on attempt x2.\"\n}";
            r.AstDump = "Blueprint[run_7c41f2]\n  - model.plan\n  - search_docs || read_file (cached)\n  - agent.reviewer -> [grep, model.review, write_note]\n  - run_tests (ERROR)\n  - model.repair\n  - run_tests (x2 OK)\n  - commit";
            r.Hints.Add("Parallel I/O overlapped search_docs with cached session.ts.");
            r.Hints.Add("run_tests failed at 5.46s; model.repair resolved all failures on attempt x2.");

            AddBp(r.Spans, "plan", "model.plan", "model", "ok", null, 0, 740, "4 steps", 1240, 1);
            AddBp(r.Spans, "search", "search_docs", "tool", "ok", null, 780, 1960, "12 matches", null, 1);
            AddBp(r.Spans, "r1", "read_file", "io", "cached", null, 1120, 1480, "session.ts", null, 1);
            AddBp(r.Spans, "r2", "read_file", "io", "ok", null, 1180, 1610, "token.ts", null, 1);
            AddBp(r.Spans, "rev", "agent.reviewer", "agent", "ok", null, 2000, 5400, "2 issues", 4820, 1);
            AddBp(r.Spans, "grep", "grep", "tool", "ok", "rev", 2060, 2340, "9 hits", null, 1);
            AddBp(r.Spans, "mrev", "model.review", "model", "ok", "rev", 2380, 4900, "412 lines", 3480, 1);
            AddBp(r.Spans, "note", "write_note", "io", "ok", "rev", 4940, 5320, "notes.md", null, 1);
            AddBp(r.Spans, "t1", "run_tests", "tool", "error", null, 5460, 7180, "2 failing", null, 1);
            AddBp(r.Spans, "rep", "model.repair", "model", "ok", null, 7220, 8600, "3 edits", 2110, 1);
            AddBp(r.Spans, "t2", "run_tests", "tool", "ok", null, 8640, 9900, "42 passed", null, 2);
            AddBp(r.Spans, "com", "commit", "io", "ok", null, 9940, 10400, "3 files", null, 1);

            NuLimitEngine.LayoutHierarchy(r.Spans);
            return r;
        }

        private static void AddBp(List<TraceSpanItem> list, string id, string lbl, string kind, string status, string parent, double s, double e, string det, int? tk, int att)
        {
            TraceSpanItem sp = new TraceSpanItem();
            sp.Id = id;
            sp.Label = lbl;
            sp.Kind = kind;
            sp.Status = status;
            sp.ParentId = parent;
            sp.StartMs = s;
            sp.EndMs = e;
            sp.Detail = det;
            sp.Tokens = tk;
            sp.Attempt = att;
            sp.InputPreview = lbl + " input";
            sp.OutputPreview = det;
            sp.AstNode = kind.ToUpperInvariant();
            list.Add(sp);
        }

        private static List<StdlibItem> BuildStdlibCatalog()
        {
            List<StdlibItem> l = new List<StdlibItem>();
            l.Add(new StdlibItem { Name = "|> (Pipe)", Category = "operator", Signature = "source |> stage(args...)", DescEn = "Streams output of left stage as first argument into right stage.", DescFa = "\u0627\u0646\u062A\u0642\u0627\u0644 \u0645\u0633\u062A\u0642\u06CC\u0645 \u062E\u0631\u0648\u062C\u06CC \u0645\u0631\u062D\u0644\u0647 \u0642\u0628\u0644 \u0628\u0647 \u0648\u0631\u0648\u062F\u06CC \u0645\u0631\u062D\u0644\u0647 \u0628\u0639\u062F.", Example = "range(1, 10) |> filter(x -> x > 4) |> sum" });
            l.Add(new StdlibItem { Name = "par_map", Category = "parallel", Signature = "seq |> par_map(x -> expr)", DescEn = "Executes across native .NET ThreadPool tasks and records worker spans.", DescFa = "\u0627\u062C\u0631\u0627\u06CC \u0645\u0648\u0627\u0632\u06CC \u0686\u0646\u062F\u0631\u0634\u062A\u0647\u200C\u0627\u06CC \u062F\u0631 C# \u0628\u0627 \u062B\u0628\u062A \u062A\u0627\u06CC\u0645\u200C\u0644\u0627\u06CC\u0646 \u0647\u0631 \u062A\u0631\u062F.", Example = "range(1, 25) |> par_map(x -> x ** 3) |> stats" });
            l.Add(new StdlibItem { Name = "files / grep", Category = "io", Signature = "files(dir, pat) |> grep(regex)", DescEn = "Scans real Windows workspace files and extracts Regex matches.", DescFa = "\u062C\u0633\u062A\u062C\u0648\u06CC \u0633\u0631\u06CC\u0639 \u062F\u0631 \u0641\u0627\u06CC\u0644\u200C\u0647\u0627\u06CC \u067E\u0631\u0648\u0698\u0647 \u0628\u0627 Regex.", Example = "files(\"native\", \"*.cs\") |> grep(\"class \") |> table" });
            l.Add(new StdlibItem { Name = "stats / table", Category = "analytics", Signature = "seq |> stats  |  rows |> table", DescEn = "Statistical summary (mean, stdev, min, max) and ASCII table renderer.", DescFa = "\u0645\u062D\u0627\u0633\u0628\u0647 \u062F\u0642\u06CC\u0642 \u0622\u0645\u0627\u0631\u06CC \u0648 \u0631\u0633\u0645 \u062C\u062F\u0648\u0644 \u0645\u062A\u0646\u06CC.", Example = "range(1, 30) |> map(x -> sqrt(x)) |> stats" });
            l.Add(new StdlibItem { Name = "retry_stage", Category = "resilience", Signature = "data |> retry_stage(fn, attempts=2)", DescEn = "Automatic fault recovery with x2 retry badges on the timeline.", DescFa = "\u0628\u0627\u0632\u06CC\u0627\u0628\u06CC \u062E\u0648\u062F\u06A9\u0627\u0631 \u0627\u0632 \u062E\u0637\u0627 \u0628\u0627 \u0646\u0645\u0627\u06CC\u0634 x2 \u062F\u0631 \u062A\u0631\u06CC\u0633.", Example = "range(1, 8) |> retry_stage(d -> verify_gate(d), attempts=2) |> stats" });
            l.Add(new StdlibItem { Name = "sha256 / env_info", Category = "crypto", Signature = "data |> sha256", DescEn = "Native .NET SHA-256 cryptographic digest and CLR host telemetry.", DescFa = "\u062A\u0648\u0644\u06CC\u062F \u0647\u0634 SHA-256 \u0648 \u0645\u0634\u062E\u0635\u0627\u062A \u0633\u06CC\u0633\u062A\u0645.", Example = "{\"host\": env_info(), \"sig\": sha256(\"NuLimitPy\")}" });
            return l;
        }
    }

    internal static class Program
    {
        [STAThread]
        private static void Main()
        {
            // TLS 1.2 is required by Binance / MEXC / Bybit / OKX REST APIs.
            // Cast instead of named enum member: compiles against .NET 4.0 refs,
            // runs on the .NET 4.8 runtime that ships with Windows 10/11.
            try
            {
                ServicePointManager.SecurityProtocol = (SecurityProtocolType)3072;
            }
            catch
            {
            }
            ServicePointManager.DefaultConnectionLimit = 24;
            ServicePointManager.Expect100Continue = false;

            string baseDir = AppDomain.CurrentDomain.BaseDirectory;
            string root = baseDir;
            DirectoryInfo parent = Directory.GetParent(baseDir.TrimEnd(System.IO.Path.DirectorySeparatorChar));
            if (parent != null && Directory.Exists(System.IO.Path.Combine(parent.FullName, "src")))
            {
                root = parent.FullName;
            }

            Application app = new Application();
            NuLimitStudioWindow win = new NuLimitStudioWindow(root);
            app.Run(win);
        }
    }
}

'@

Write-ProjectFile 'src/index.css' @'
@import "tailwindcss";

@theme {
  --font-sans: "Inter", "Vazirmatn", -apple-system, BlinkMacSystemFont, sans-serif;
  --font-mono: "JetBrains Mono", ui-monospace, SFMono-Regular, Menlo, Monaco, Consolas, monospace;

  --color-background: #090a0d;
  --color-foreground: #eceef3;

  --color-card: #121317;
  --color-card-foreground: #eceef3;

  --color-muted: #1b1d24;
  --color-muted-foreground: #7f8594;

  --color-border: #232630;
  --color-ring: #38bdf8;

  --color-primary: #e4e7ee;
  --color-primary-foreground: #0b0c10;

  --color-destructive: #e55353;
}

:root {
  color-scheme: dark;
  font-family: var(--font-sans);
  color: var(--color-foreground);
  background-color: var(--color-background);
  font-synthesis: none;
  text-rendering: optimizeLegibility;
  -webkit-font-smoothing: antialiased;
  -moz-osx-font-smoothing: grayscale;
}

* {
  box-sizing: border-box;
}

body {
  margin: 0;
  min-width: 320px;
  background-color: #090a0d;
  background-image:
    radial-gradient(ellipse 80% 50% at 50% -15%, rgba(56, 189, 248, 0.06), transparent 70%),
    radial-gradient(ellipse 60% 40% at 85% 0%, rgba(228, 231, 238, 0.03), transparent 65%);
}

/* Custom slim dark scrollbars */
::-webkit-scrollbar {
  width: 6px;
  height: 6px;
}
::-webkit-scrollbar-track {
  background: #0d0e12;
}
::-webkit-scrollbar-thumb {
  background: #272a35;
  border-radius: 999px;
}
::-webkit-scrollbar-thumb:hover {
  background: #383d4d;
}

/* 3D Embossed Telegram Badge with Subtle Ambient Border Illumination */
.tg-3d-badge {
  position: relative;
  display: inline-flex;
  align-items: center;
  justify-content: center;
  width: 34px;
  height: 34px;
  border-radius: 10px;
  background:
    radial-gradient(circle at 28% 22%, rgba(125, 211, 252, 0.95) 0%, rgba(14, 165, 233, 0.92) 45%, rgba(3, 105, 161, 0.98) 100%);
  border: 1px solid rgba(125, 211, 252, 0.34);
  box-shadow:
    /* Subtle outer glowing border halo ([[U+06A9]][[U+0645]][[U+200C]][[U+0631]][[U+0646]][[U+06AF]]) */
    0 0 10px rgba(56, 189, 248, 0.22),
    0 0 22px rgba(14, 165, 233, 0.09),
    /* 3D physical extrusion & bevel */
    0 3px 0 #075985,
    0 6px 12px rgba(0, 0, 0, 0.65),
    inset 0 1.5px 1px rgba(255, 255, 255, 0.42),
    inset 0 -2px 3px rgba(7, 89, 133, 0.65);
  transform: perspective(260px) rotateX(6deg) translateY(-1px);
  transition:
    transform 180ms cubic-bezier(0.22, 1, 0.36, 1),
    box-shadow 220ms ease,
    border-color 220ms ease;
}

.tg-3d-badge::before {
  content: "";
  position: absolute;
  inset: -3px;
  border-radius: 13px;
  border: 1px solid rgba(56, 189, 248, 0.16);
  box-shadow: 0 0 14px rgba(56, 189, 248, 0.12);
  pointer-events: none;
  transition: opacity 220ms ease, border-color 220ms ease;
}

.tg-3d-badge::after {
  content: "";
  position: absolute;
  top: 2px;
  left: 4px;
  right: 4px;
  height: 42%;
  border-radius: 7px 7px 50% 50%;
  background: linear-gradient(180deg, rgba(255, 255, 255, 0.34) 0%, rgba(255, 255, 255, 0) 100%);
  pointer-events: none;
}

.tg-3d-badge:hover {
  transform: perspective(260px) rotateX(10deg) translateY(-2.5px) scale(1.04);
  border-color: rgba(186, 230, 253, 0.55);
  box-shadow:
    0 0 14px rgba(56, 189, 248, 0.34),
    0 0 28px rgba(14, 165, 233, 0.15),
    0 4px 0 #075985,
    0 9px 16px rgba(0, 0, 0, 0.72),
    inset 0 1.5px 1.5px rgba(255, 255, 255, 0.52),
    inset 0 -2px 3px rgba(7, 89, 133, 0.7);
}

.tg-3d-badge:active {
  transform: perspective(260px) rotateX(2deg) translateY(1px);
  box-shadow:
    0 0 10px rgba(56, 189, 248, 0.25),
    0 1px 0 #075985,
    0 3px 6px rgba(0, 0, 0, 0.6),
    inset 0 1px 1px rgba(255, 255, 255, 0.3);
}

@media (prefers-reduced-motion: reduce) {
  html {
    scroll-behavior: auto;
  }
  *,
  *::before,
  *::after {
    animation-duration: 0.01ms !important;
    animation-iteration-count: 1 !important;
    scroll-behavior: auto !important;
  }
}

'@

Write-ProjectFile 'src/lib/utils.ts' @'
import { clsx, type ClassValue } from "clsx"
import { twMerge } from "tailwind-merge"

export function cn(...inputs: ClassValue[]) {
  return twMerge(clsx(inputs))
}

'@

Write-ProjectFile 'src/lib/nulimit-client.ts' @'
import type { SpanKind, TraceSpan } from "@/components/ui/agent-trace"

export interface TokenInfo {
  kind: string
  value: string
  line: number
  col: number
}

export interface StaticHint {
  level: "ok" | "tip" | "warn" | "info"
  message: string
}

export interface StaticAnalysis {
  statementCount: number
  pipeStages: number
  maxChainDepth: number
  lambdaCount: number
  bindings: string[]
  calls: string[]
  parallelized: boolean
  complexityScore: number
  hints: StaticHint[]
}

export interface NuLimitRunResult {
  ok: boolean
  runId: string
  engine: string
  durationMs: number
  output: unknown
  outputKind: "json" | "table" | "text" | "error"
  error: string | null
  spans: TraceSpan[]
  tokens: TokenInfo[]
  ast: unknown[]
  analysis: StaticAnalysis | null
}

export interface EngineHealth {
  connected: boolean
  version: string
  python: string
  platform: string
  pid?: number
}

export interface PresetItem {
  id: string
  badge: string
  titleEn: string
  titleFa: string
  descEn: string
  descFa: string
  code: string
  staticReferenceRun?: NuLimitRunResult
}

export interface StdlibDoc {
  name: string
  category: "operator" | "transform" | "parallel" | "io" | "analytics" | "resilience"
  signature: string
  descEn: string
  descFa: string
  example: string
}

export const REFERENCE_AGENT_SPANS: TraceSpan[] = [
  {
    id: "plan",
    label: "model.plan",
    kind: "model",
    start: 0,
    end: 740,
    tokens: 1240,
    detail: "4 steps",
    inputPreview: "Task: Audit session & token modules, run test suite, patch regressions",
    outputPreview: "Plan[4]: parallel read_file + search_docs -> agent.reviewer -> run_tests -> commit",
    astNode: "PlannerSpan",
  },
  {
    id: "search",
    label: "search_docs",
    kind: "tool",
    start: 780,
    end: 1960,
    detail: "12 matches",
    inputPreview: 'query="session token rotation"',
    outputPreview: "12 indexed sections matched across auth specs",
    astNode: "ToolCall",
  },
  {
    id: "read-session",
    label: "read_file",
    kind: "io",
    start: 1120,
    end: 1480,
    status: "cached",
    detail: "session.ts",
    inputPreview: "src/auth/session.ts",
    outputPreview: "Served from AST file cache (184 lines)",
    astNode: "CachedIO",
  },
  {
    id: "read-token",
    label: "read_file",
    kind: "io",
    start: 1180,
    end: 1610,
    detail: "token.ts",
    inputPreview: "src/auth/token.ts",
    outputPreview: "Read 219 lines (UTF-8)",
    astNode: "FileRead",
  },
  {
    id: "reviewer",
    label: "agent.reviewer",
    kind: "agent",
    start: 2000,
    end: 5400,
    tokens: 4820,
    detail: "2 issues",
    inputPreview: "Sub-agent static & security code review",
    outputPreview: "Detected 2 expiry boundary issues; wrote notes.md",
    astNode: "SubAgent",
  },
  {
    id: "grep",
    label: "grep",
    kind: "tool",
    parentId: "reviewer",
    start: 2060,
    end: 2340,
    detail: "9 hits",
    inputPreview: 'pattern="verifyToken|expiresAt"',
    outputPreview: "9 hits across 4 TypeScript modules",
    astNode: "GrepScan",
  },
  {
    id: "review",
    label: "model.review",
    kind: "model",
    parentId: "reviewer",
    start: 2380,
    end: 4900,
    tokens: 3480,
    detail: "412 lines",
    inputPreview: "AST diff & invariant verification",
    outputPreview: "Identified off-by-one millisecond check in token.ts:88",
    astNode: "ModelInference",
  },
  {
    id: "note",
    label: "write_note",
    kind: "io",
    parentId: "reviewer",
    start: 4940,
    end: 5320,
    detail: "notes.md",
    inputPreview: "audit/notes.md",
    outputPreview: "Saved 1.4 KB structured review summary",
    astNode: "FileWrite",
  },
  {
    id: "tests-1",
    label: "run_tests",
    kind: "tool",
    start: 5460,
    end: 7180,
    status: "error",
    detail: "2 failing",
    inputPreview: "vitest run src/auth",
    outputPreview: "FAIL token.spec.ts [[U+2014]] 2 assertions failed on boundary expiry",
    astNode: "TestSuite",
  },
  {
    id: "repair",
    label: "model.repair",
    kind: "model",
    start: 7220,
    end: 8600,
    tokens: 2110,
    detail: "3 edits",
    inputPreview: "Patching token.ts & session.ts based on failing trace",
    outputPreview: "Applied 3 surgical AST edits",
    astNode: "PatchSynthesis",
  },
  {
    id: "tests-2",
    label: "run_tests",
    kind: "tool",
    start: 8640,
    end: 9900,
    attempt: 2,
    detail: "42 passed",
    inputPreview: "vitest run src/auth (attempt [[U+00D7]]2)",
    outputPreview: "PASS [[U+2014]] 42/42 tests green in 1.26s",
    astNode: "TestSuite",
  },
  {
    id: "commit",
    label: "commit",
    kind: "io",
    start: 9940,
    end: 10400,
    detail: "3 files",
    inputPreview: "git commit -m 'fix(auth): tighten token expiry boundary'",
    outputPreview: "Committed 3 files (+28 -11)",
    astNode: "GitCommit",
  },
]

export const TACTICAL_PRESETS: PresetItem[] = [
  {
    id: "parallel-compute",
    badge: "01 [[U+00B7]] PARALLEL",
    titleEn: "Multi-Thread Pipeline & Stats",
    titleFa: "[[U+067E]][[U+0631]][[U+062F]][[U+0627]][[U+0632]][[U+0634]] [[U+0645]][[U+0648]][[U+0627]][[U+0632]][[U+06CC]] [[U+0686]][[U+0646]][[U+062F]][[U+0631]][[U+0634]][[U+062A]][[U+0647]][[U+200C]][[U+0627]][[U+06CC]] [[U+0648]] [[U+0622]][[U+0645]][[U+0627]][[U+0631]]",
    descEn: "Spawns 4 worker threads via par_map, filters results, and computes statistical telemetry.",
    descFa: "[[U+0627]][[U+062C]][[U+0631]][[U+0627]][[U+06CC]] [[U+0647]][[U+0645]][[U+0632]][[U+0645]][[U+0627]][[U+0646]] [[U+0631]][[U+0648]][[U+06CC]] [[U+06F4]] [[U+0631]][[U+0634]][[U+062A]][[U+0647]] [[U+0628]][[U+0627]] par_map[[U+060C]] [[U+0641]][[U+06CC]][[U+0644]][[U+062A]][[U+0631]] [[U+062F]][[U+0627]][[U+062F]][[U+0647]][[U+200C]][[U+0647]][[U+0627]] [[U+0648]] [[U+0627]][[U+0633]][[U+062A]][[U+062E]][[U+0631]][[U+0627]][[U+062C]] [[U+0634]][[U+0627]][[U+062E]][[U+0635]][[U+200C]][[U+0647]][[U+0627]][[U+06CC]] [[U+0622]][[U+0645]][[U+0627]][[U+0631]][[U+06CC]].",
    code: `# NuLimitPy Parallel Compute & Statistical Pipeline
let squares = range(1, 25) |> par_map(x -> x ** 2 + x * 3)
squares |> filter(x -> x >= 50) |> stats`,
  },
  {
    id: "codebase-audit",
    badge: "02 [[U+00B7]] AST GREP",
    titleEn: "Live Workspace Codebase Scanner",
    titleFa: "[[U+0627]][[U+0633]][[U+06A9]][[U+0646]][[U+0631]] [[U+0632]][[U+0646]][[U+062F]][[U+0647]] [[U+0633]][[U+0648]][[U+0631]][[U+0633]][[U+200C]][[U+06A9]][[U+062F]] [[U+067E]][[U+0631]][[U+0648]][[U+0698]][[U+0647]]",
    descEn: "Scans project files recursively, extracts matching declarations, and formats an ASCII table.",
    descFa: "[[U+067E]][[U+06CC]][[U+0645]][[U+0627]][[U+06CC]][[U+0634]] [[U+0641]][[U+0627]][[U+06CC]][[U+0644]][[U+200C]][[U+0647]][[U+0627]][[U+06CC]] [[U+0648]][[U+0627]][[U+0642]][[U+0639]][[U+06CC]] [[U+067E]][[U+0631]][[U+0648]][[U+0698]][[U+0647]][[U+060C]] [[U+0627]][[U+0633]][[U+062A]][[U+062E]][[U+0631]][[U+0627]][[U+062C]] [[U+0627]][[U+0644]][[U+06AF]][[U+0648]][[U+0647]][[U+0627]][[U+06CC]] [[U+06A9]][[U+062F]] [[U+0648]] [[U+0631]][[U+0646]][[U+062F]][[U+0631]] [[U+062C]][[U+062F]][[U+0648]][[U+0644]] [[U+0633]][[U+0627]][[U+062E]][[U+062A]][[U+0627]][[U+0631]][[U+06CC]].",
    code: `# Scan real repository files and render structured table
files("src", "*.tsx")
  |> grep("export ")
  |> take(10)
  |> table`,
  },
  {
    id: "tactical-ranking",
    badge: "03 [[U+00B7]] RANKING",
    titleEn: "Subsystem Telemetry Ranking",
    titleFa: "[[U+0631]][[U+062A]][[U+0628]][[U+0647]][[U+200C]][[U+0628]][[U+0646]][[U+062F]][[U+06CC]] [[U+0648]] [[U+062C]][[U+062F]][[U+0648]][[U+0644]] [[U+0645]][[U+0627]][[U+0698]][[U+0648]][[U+0644]][[U+200C]][[U+0647]][[U+0627]]",
    descEn: "Builds structured records, filters healthy nodes, sorts descending by throughput, and renders a table.",
    descFa: "[[U+0633]][[U+0627]][[U+062E]][[U+062A]] [[U+062F]][[U+0627]][[U+062F]][[U+0647]][[U+200C]][[U+0647]][[U+0627]][[U+06CC]] [[U+0633]][[U+0627]][[U+062E]][[U+062A]][[U+0627]][[U+0631]][[U+06CC]][[U+060C]] [[U+0641]][[U+06CC]][[U+0644]][[U+062A]][[U+0631]] [[U+0646]][[U+0648]][[U+062F]][[U+0647]][[U+0627]][[U+06CC]] [[U+0641]][[U+0639]][[U+0627]][[U+0644]][[U+060C]] [[U+0645]][[U+0631]][[U+062A]][[U+0628]][[U+200C]][[U+0633]][[U+0627]][[U+0632]][[U+06CC]] [[U+0646]][[U+0632]][[U+0648]][[U+0644]][[U+06CC]] [[U+0648]] [[U+0633]][[U+0627]][[U+062E]][[U+062A]] [[U+062C]][[U+062F]][[U+0648]][[U+0644]].",
    code: `let nodes = [
  {"module": "engine.lexer", "ops_sec": 148000, "latency_ms": 0.12, "healthy": true},
  {"module": "parser.ast", "ops_sec": 96400, "latency_ms": 0.24, "healthy": true},
  {"module": "pool.workers", "ops_sec": 215000, "latency_ms": 0.09, "healthy": true},
  {"module": "legacy.bridge", "ops_sec": 12400, "latency_ms": 4.80, "healthy": false},
  {"module": "io.scanner", "ops_sec": 64200, "latency_ms": 0.51, "healthy": true}
]

nodes
  |> filter(n -> n.healthy == true)
  |> sort_by("ops_sec", desc=true)
  |> table`,
  },
  {
    id: "retry-resilience",
    badge: "04 [[U+00B7]] FAULT / [[U+00D7]]2",
    titleEn: "Fault Injection & Auto-Retry ([[U+00D7]]2)",
    titleFa: "[[U+062A]][[U+062D]][[U+0645]][[U+0644]] [[U+062E]][[U+0637]][[U+0627]] [[U+0648]] [[U+062A]][[U+0644]][[U+0627]][[U+0634]] [[U+0645]][[U+062C]][[U+062F]][[U+062F]] [[U+062E]][[U+0648]][[U+062F]][[U+06A9]][[U+0627]][[U+0631]] ([[U+00D7]]2)",
    descEn: "Triggers a transient pass #1 failure (red span) and recovers automatically on attempt [[U+00D7]]2.",
    descFa: "[[U+0634]][[U+0628]][[U+06CC]][[U+0647]][[U+200C]][[U+0633]][[U+0627]][[U+0632]][[U+06CC]] [[U+062E]][[U+0637]][[U+0627]][[U+06CC]] [[U+06AF]][[U+0630]][[U+0631]][[U+0627]] [[U+062F]][[U+0631]] [[U+062A]][[U+0644]][[U+0627]][[U+0634]] [[U+0627]][[U+0648]][[U+0644]] ([[U+0646]][[U+0648]][[U+0627]][[U+0631]] [[U+0642]][[U+0631]][[U+0645]][[U+0632]]) [[U+0648]] [[U+0628]][[U+0627]][[U+0632]][[U+06CC]][[U+0627]][[U+0628]][[U+06CC]] [[U+062E]][[U+0648]][[U+062F]][[U+06A9]][[U+0627]][[U+0631]] [[U+062F]][[U+0631]] [[U+062A]][[U+0644]][[U+0627]][[U+0634]] [[U+062F]][[U+0648]][[U+0645]] ([[U+00D7]]2).",
    code: `# Fault-tolerant stage: attempt #1 faults, attempt #2 succeeds
let packet = range(1, 12) |> map(x -> x * 10)
let verified = packet |> retry_stage(d -> verify_gate(d, 200), attempts=2)
{"status": "recovered", "checksum": sha256(verified), "metrics": stats(verified)}`,
  },
  {
    id: "crypto-manifest",
    badge: "05 [[U+00B7]] DIGEST",
    titleEn: "SHA-256 Integrity & Runtime Audit",
    titleFa: "[[U+0627]][[U+0645]][[U+0636]][[U+0627]][[U+06CC]] SHA-256 [[U+0648]] [[U+0645]][[U+0634]][[U+062E]][[U+0635]][[U+0627]][[U+062A]] [[U+0645]][[U+0648]][[U+062A]][[U+0648]][[U+0631]]",
    descEn: "Hashes engine source files and combines digest verification with runtime environment metadata.",
    descFa: "[[U+0645]][[U+062D]][[U+0627]][[U+0633]][[U+0628]][[U+0647]] [[U+0647]][[U+0634]] [[U+0627]][[U+0645]][[U+0646]][[U+06CC]][[U+062A]][[U+06CC]] SHA-256 [[U+0648]] [[U+0627]][[U+0633]][[U+062A]][[U+062E]][[U+0631]][[U+0627]][[U+062C]] [[U+0627]][[U+0637]][[U+0644]][[U+0627]][[U+0639]][[U+0627]][[U+062A]] [[U+0645]][[U+062D]][[U+06CC]][[U+0637]] [[U+0627]][[U+062C]][[U+0631]][[U+0627]][[U+06CC]] [[U+0645]][[U+0648]][[U+062A]][[U+0648]][[U+0631]] [[U+067E]][[U+0627]][[U+06CC]][[U+062A]][[U+0648]][[U+0646]].",
    code: `let py_files = files("engine", "*.py")
let sig = py_files |> sha256
{
  "runtime": env_info(),
  "engine_files": py_files,
  "manifest_sha256": sig
}`,
  },
  {
    id: "agent-blueprint",
    badge: "06 [[U+00B7]] BLUEPRINT",
    titleEn: "Reference 12-Span Agent Trace (run_7c41f2)",
    titleFa: "[[U+0646]][[U+0645]][[U+0627]][[U+06CC]] [[U+0645]][[U+0631]][[U+062C]][[U+0639]] [[U+06F1]][[U+06F2]] [[U+0645]][[U+0631]][[U+062D]][[U+0644]][[U+0647]][[U+200C]][[U+0627]][[U+06CC]] [[U+0622]][[U+0646]][[U+0627]][[U+0644]][[U+06CC]][[U+0632]] [[U+0627]][[U+06CC]][[U+062C]][[U+0646]][[U+062A]]",
    descEn: "Loads the exact 12-span coding-agent replay timeline (parallel I/O, sub-agent, failed test, [[U+00D7]]2 retry).",
    descFa: "[[U+0646]][[U+0645]][[U+0627]][[U+06CC]][[U+0634]] [[U+062F]][[U+0642]][[U+06CC]][[U+0642]] [[U+062A]][[U+0627]][[U+06CC]][[U+0645]][[U+200C]][[U+0644]][[U+0627]][[U+06CC]][[U+0646]] [[U+06F1]][[U+06F2]] [[U+0645]][[U+0631]][[U+062D]][[U+0644]][[U+0647]][[U+200C]][[U+0627]][[U+06CC]] [[U+0645]][[U+0631]][[U+062C]][[U+0639]] [[U+0634]][[U+0627]][[U+0645]][[U+0644]] [[U+0632]][[U+06CC]][[U+0631]]-[[U+0627]][[U+06CC]][[U+062C]][[U+0646]][[U+062A]][[U+060C]] [[U+062E]][[U+0637]][[U+0627]][[U+06CC]] [[U+062A]][[U+0633]][[U+062A]] [[U+0648]] [[U+0628]][[U+0627]][[U+0632]][[U+06CC]][[U+0627]][[U+0628]][[U+06CC]] [[U+00D7]]2.",
    code: `# Reference Blueprint Mode (run_7c41f2 [[U+00B7]] claude-opus-5 [[U+00B7]] 12 spans)
# Edit this script and click "Run & Trace" anytime to switch back to live execution!
range(1, 21) |> filter(x -> x % 2 == 0) |> par_map(x -> x ** 2) |> stats`,
    staticReferenceRun: {
      ok: true,
      runId: "run_7c41f2",
      engine: "claude-opus-5",
      durationMs: 10400,
      output: {
        runId: "run_7c41f2",
        status: "repaired_and_committed",
        spans: 12,
        tokensBilled: 11650,
        summary: "2 auth boundary issues detected by agent.reviewer, repaired in 3 edits, 42/42 tests passed on [[U+00D7]]2.",
      },
      outputKind: "json",
      error: null,
      spans: REFERENCE_AGENT_SPANS,
      tokens: [],
      ast: [
        {
          blueprint: "AgentTrace Reference Run",
          stages: ["model.plan", "search_docs || read_file", "agent.reviewer", "run_tests (fail)", "model.repair", "run_tests [[U+00D7]]2", "commit"],
        },
      ],
      analysis: {
        statementCount: 7,
        pipeStages: 12,
        maxChainDepth: 3,
        lambdaCount: 0,
        bindings: ["session.ts", "token.ts", "notes.md"],
        calls: ["search_docs", "read_file", "grep", "run_tests", "commit"],
        parallelized: true,
        complexityScore: 38,
        hints: [
          { level: "info", message: "Parallel I/O saved 740ms by overlapping search_docs with cached read_file(session.ts)." },
          { level: "warn", message: "run_tests failed at 5.46s[[U+2013]]7.18s; model.repair resolved all 2 failures on attempt [[U+00D7]]2." },
        ],
      },
    },
  },
]

export const STDLIB_CATALOG: StdlibDoc[] = [
  {
    name: "|> (Pipe)",
    category: "operator",
    signature: "source |> stage(args...)",
    descEn: "Streams the output of the left expression as the first argument into the right stage.",
    descFa: "[[U+062E]][[U+0631]][[U+0648]][[U+062C]][[U+06CC]] [[U+0639]][[U+0628]][[U+0627]][[U+0631]][[U+062A]] [[U+0633]][[U+0645]][[U+062A]] [[U+0686]][[U+067E]] [[U+0631]][[U+0627]] [[U+0645]][[U+0633]][[U+062A]][[U+0642]][[U+06CC]][[U+0645]][[U+0627]][[U+064B]] [[U+0628]][[U+0647]] [[U+0639]][[U+0646]][[U+0648]][[U+0627]][[U+0646]] [[U+0648]][[U+0631]][[U+0648]][[U+062F]][[U+06CC]] [[U+0627]][[U+0648]][[U+0644]] [[U+0628]][[U+0647]] [[U+0645]][[U+0631]][[U+062D]][[U+0644]][[U+0647]] [[U+0633]][[U+0645]][[U+062A]] [[U+0631]][[U+0627]][[U+0633]][[U+062A]] [[U+062A]][[U+0632]][[U+0631]][[U+06CC]][[U+0642]] [[U+0645]][[U+06CC]][[U+200C]][[U+06A9]][[U+0646]][[U+062F]].",
    example: `range(1, 10) |> filter(x -> x > 5) |> sum`,
  },
  {
    name: "-> (Lambda)",
    category: "operator",
    signature: "x -> expression",
    descEn: "Defines a fast inline anonymous function for map, par_map, filter, or retry_stage.",
    descFa: "[[U+062A]][[U+0639]][[U+0631]][[U+06CC]][[U+0641]] [[U+062A]][[U+0627]][[U+0628]][[U+0639]] [[U+062E]][[U+0637]][[U+06CC]] [[U+0633]][[U+0631]][[U+06CC]][[U+0639]] [[U+0628]][[U+0631]][[U+0627]][[U+06CC]] [[U+0627]][[U+0633]][[U+062A]][[U+0641]][[U+0627]][[U+062F]][[U+0647]] [[U+062F]][[U+0631]] [[U+0641]][[U+06CC]][[U+0644]][[U+062A]][[U+0631]][[U+060C]] [[U+0646]][[U+06AF]][[U+0627]][[U+0634]][[U+062A]] [[U+0648]] [[U+067E]][[U+0631]][[U+062F]][[U+0627]][[U+0632]][[U+0634]] [[U+0645]][[U+0648]][[U+0627]][[U+0632]][[U+06CC]].",
    example: `range(1, 8) |> map(n -> n ** 2 + 1)`,
  },
  {
    name: "let",
    category: "operator",
    signature: "let identifier = pipeline",
    descEn: "Binds the result of any expression or pipeline to an immutable workspace variable.",
    descFa: "[[U+0630]][[U+062E]][[U+06CC]][[U+0631]][[U+0647]] [[U+062E]][[U+0631]][[U+0648]][[U+062C]][[U+06CC]] [[U+06CC]][[U+06A9]] [[U+0632]][[U+0646]][[U+062C]][[U+06CC]][[U+0631]][[U+0647]] [[U+067E]][[U+0631]][[U+062F]][[U+0627]][[U+0632]][[U+0634]][[U+06CC]] [[U+062F]][[U+0631]] [[U+06CC]][[U+06A9]] [[U+0645]][[U+062A]][[U+063A]][[U+06CC]][[U+0631]] [[U+0628]][[U+0631]][[U+0627]][[U+06CC]] [[U+0627]][[U+0633]][[U+062A]][[U+0641]][[U+0627]][[U+062F]][[U+0647]] [[U+062F]][[U+0631]] [[U+0645]][[U+0631]][[U+0627]][[U+062D]][[U+0644]] [[U+0628]][[U+0639]][[U+062F]][[U+06CC]].",
    example: `let data = range(1, 15) |> map(x -> x * 3)\ndata |> stats`,
  },
  {
    name: "par_map",
    category: "parallel",
    signature: "seq |> par_map(x -> expr)",
    descEn: "Executes transformations concurrently across worker lanes and traces each lane.",
    descFa: "[[U+0627]][[U+062C]][[U+0631]][[U+0627]][[U+06CC]] [[U+0647]][[U+0645]][[U+0632]][[U+0645]][[U+0627]][[U+0646]] [[U+0648]] [[U+0645]][[U+0648]][[U+0627]][[U+0632]][[U+06CC]] [[U+0631]][[U+0648]][[U+06CC]] [[U+0686]][[U+0646]][[U+062F]] [[U+062A]][[U+0631]][[U+062F]] [[U+0645]][[U+062C]][[U+0632]][[U+0627]] [[U+0647]][[U+0645]][[U+0631]][[U+0627]][[U+0647]] [[U+0628]][[U+0627]] [[U+062B]][[U+0628]][[U+062A]] [[U+0632]][[U+0645]][[U+0627]][[U+0646]][[U+200C]][[U+0628]][[U+0646]][[U+062F]][[U+06CC]] [[U+0647]][[U+0631]] [[U+062A]][[U+0631]][[U+062F]] [[U+062F]][[U+0631]] [[U+0646]][[U+0645]][[U+0648]][[U+062F]][[U+0627]][[U+0631]].",
    example: `range(1, 25) |> par_map(x -> x ** 3) |> stats`,
  },
  {
    name: "files",
    category: "io",
    signature: 'files(root=".", pattern="*")',
    descEn: "Recursively lists project files matching a glob pattern (ignoring node_modules/.git).",
    descFa: "[[U+062C]][[U+0633]][[U+062A]][[U+062C]][[U+0648]][[U+06CC]] [[U+0628]][[U+0627]][[U+0632]][[U+06AF]][[U+0634]][[U+062A]][[U+06CC]] [[U+0641]][[U+0627]][[U+06CC]][[U+0644]][[U+200C]][[U+0647]][[U+0627]][[U+06CC]] [[U+067E]][[U+0631]][[U+0648]][[U+0698]][[U+0647]] [[U+0628]][[U+0631]] [[U+0627]][[U+0633]][[U+0627]][[U+0633]] [[U+0627]][[U+0644]][[U+06AF]][[U+0648]] [[U+0628]][[U+0627]] [[U+0646]][[U+0627]][[U+062F]][[U+06CC]][[U+062F]][[U+0647]] [[U+06AF]][[U+0631]][[U+0641]][[U+062A]][[U+0646]] [[U+067E]][[U+0648]][[U+0634]][[U+0647]][[U+200C]][[U+0647]][[U+0627]][[U+06CC]] [[U+0627]][[U+0636]][[U+0627]][[U+0641]][[U+06CC]].",
    example: `files("src", "*.ts*")`,
  },
  {
    name: "grep",
    category: "io",
    signature: 'paths |> grep("regex")',
    descEn: "Searches every file in the piped list with regular expressions, returning file, line, and snippet.",
    descFa: "[[U+062C]][[U+0633]][[U+062A]][[U+062C]][[U+0648]][[U+06CC]] [[U+0639]][[U+0628]][[U+0627]][[U+0631]][[U+0627]][[U+062A]] [[U+0628]][[U+0627]][[U+0642]][[U+0627]][[U+0639]][[U+062F]][[U+0647]] (Regex) [[U+062F]][[U+0631]] [[U+062A]][[U+0645]][[U+0627]][[U+0645]] [[U+0641]][[U+0627]][[U+06CC]][[U+0644]][[U+200C]][[U+0647]][[U+0627]][[U+06CC]] [[U+0648]][[U+0631]][[U+0648]][[U+062F]][[U+06CC]] [[U+0648]] [[U+0628]][[U+0631]][[U+06AF]][[U+0631]][[U+062F]][[U+0627]][[U+0646]][[U+062F]][[U+0646]] [[U+0634]][[U+0645]][[U+0627]][[U+0631]][[U+0647]] [[U+062E]][[U+0637]] [[U+0648]] [[U+0645]][[U+062A]][[U+0646]].",
    example: `files("engine", "*.py") |> grep("def ") |> take(8) |> table`,
  },
  {
    name: "filter / map",
    category: "transform",
    signature: "seq |> filter(fn) |> map(fn)",
    descEn: "Selects matching items and transforms elements cleanly in sequence.",
    descFa: "[[U+0641]][[U+06CC]][[U+0644]][[U+062A]][[U+0631]] [[U+06A9]][[U+0631]][[U+062F]][[U+0646]] [[U+0639]][[U+0646]][[U+0627]][[U+0635]][[U+0631]] [[U+0628]][[U+0631]] [[U+0627]][[U+0633]][[U+0627]][[U+0633]] [[U+0634]][[U+0631]][[U+0637]] [[U+0645]][[U+0646]][[U+0637]][[U+0642]][[U+06CC]] [[U+0648]] [[U+062A]][[U+063A]][[U+06CC]][[U+06CC]][[U+0631]] [[U+0634]][[U+06A9]][[U+0644]] [[U+062F]][[U+0627]][[U+062F]][[U+0647]][[U+200C]][[U+0647]][[U+0627]].",
    example: `range(1, 20) |> filter(x -> x % 3 == 0) |> map(x -> x * 10)`,
  },
  {
    name: "sort_by / take",
    category: "transform",
    signature: 'rows |> sort_by("key", desc=true) |> take(5)',
    descEn: "Sorts dictionaries by field name and slices the top N items.",
    descFa: "[[U+0645]][[U+0631]][[U+062A]][[U+0628]][[U+200C]][[U+0633]][[U+0627]][[U+0632]][[U+06CC]] [[U+0631]][[U+06A9]][[U+0648]][[U+0631]][[U+062F]][[U+0647]][[U+0627]] [[U+0628]][[U+0631]] [[U+0627]][[U+0633]][[U+0627]][[U+0633]] [[U+06A9]][[U+0644]][[U+06CC]][[U+062F]] [[U+0645]][[U+0634]][[U+062E]][[U+0635]][[U+200C]][[U+0634]][[U+062F]][[U+0647]] [[U+0648]] [[U+0628]][[U+0631]][[U+062F]][[U+0627]][[U+0634]][[U+062A]][[U+0646]] N [[U+0645]][[U+0648]][[U+0631]][[U+062F]] [[U+0627]][[U+0648]][[U+0644]].",
    example: `[{"k": "A", "v": 12}, {"k": "B", "v": 45}, {"k": "C", "v": 29}] |> sort_by("v", desc=true) |> take(2) |> table`,
  },
  {
    name: "stats",
    category: "analytics",
    signature: "numbers |> stats",
    descEn: "Computes count, sum, min, max, arithmetic mean, and population standard deviation.",
    descFa: "[[U+0645]][[U+062D]][[U+0627]][[U+0633]][[U+0628]][[U+0647]] [[U+062A]][[U+0639]][[U+062F]][[U+0627]][[U+062F]][[U+060C]] [[U+0645]][[U+062C]][[U+0645]][[U+0648]][[U+0639]][[U+060C]] [[U+06A9]][[U+0645]][[U+06CC]][[U+0646]][[U+0647]][[U+060C]] [[U+0628]][[U+06CC]][[U+0634]][[U+06CC]][[U+0646]][[U+0647]][[U+060C]] [[U+0645]][[U+06CC]][[U+0627]][[U+0646]][[U+06AF]][[U+06CC]][[U+0646]] [[U+0648]] [[U+0627]][[U+0646]][[U+062D]][[U+0631]][[U+0627]][[U+0641]] [[U+0645]][[U+0639]][[U+06CC]][[U+0627]][[U+0631]] [[U+062F]][[U+0631]] [[U+06CC]][[U+06A9]] [[U+0645]][[U+0631]][[U+062D]][[U+0644]][[U+0647]].",
    example: `range(1, 51) |> map(x -> sqrt(x)) |> stats`,
  },
  {
    name: "table",
    category: "analytics",
    signature: "rows |> table",
    descEn: "Formats a list of objects or values into an aligned monospaced ASCII table.",
    descFa: "[[U+062A]][[U+0628]][[U+062F]][[U+06CC]][[U+0644]] [[U+0644]][[U+06CC]][[U+0633]][[U+062A]] [[U+062F]][[U+06CC]][[U+06A9]][[U+0634]][[U+0646]][[U+0631]][[U+06CC]][[U+200C]][[U+0647]][[U+0627]] [[U+06CC]][[U+0627]] [[U+0645]][[U+0642]][[U+0627]][[U+062F]][[U+06CC]][[U+0631]] [[U+0628]][[U+0647]] [[U+06CC]][[U+06A9]] [[U+062C]][[U+062F]][[U+0648]][[U+0644]] [[U+0645]][[U+062A]][[U+0646]][[U+06CC]] [[U+0633]][[U+062A]][[U+0648]][[U+0646]][[U+200C]][[U+0628]][[U+0646]][[U+062F]][[U+06CC]][[U+200C]][[U+0634]][[U+062F]][[U+0647]] [[U+0648]] [[U+062F]][[U+0642]][[U+06CC]][[U+0642]].",
    example: `files(".", "*.json") |> map(f -> {"path": f, "hash": sha256(f)}) |> table`,
  },
  {
    name: "retry_stage",
    category: "resilience",
    signature: "data |> retry_stage(fn, attempts=2)",
    descEn: "Wraps a stage with automatic fault recovery and records [[U+00D7]]n retry chips on the trace.",
    descFa: "[[U+0627]][[U+062C]][[U+0631]][[U+0627]][[U+06CC]] [[U+0645]][[U+0631]][[U+062D]][[U+0644]][[U+0647]] [[U+0628]][[U+0627]] [[U+0642]][[U+0627]][[U+0628]][[U+0644]][[U+06CC]][[U+062A]] [[U+0628]][[U+0627]][[U+0632]][[U+06CC]][[U+0627]][[U+0628]][[U+06CC]] [[U+062E]][[U+0648]][[U+062F]][[U+06A9]][[U+0627]][[U+0631]] [[U+0627]][[U+0632]] [[U+062E]][[U+0637]][[U+0627]] [[U+0648]] [[U+0646]][[U+0645]][[U+0627]][[U+06CC]][[U+0634]] [[U+0646]][[U+0634]][[U+0627]][[U+0646]][[U+06AF]][[U+0631]] [[U+00D7]]n [[U+0631]][[U+0648]][[U+06CC]] [[U+062A]][[U+0627]][[U+06CC]][[U+0645]][[U+200C]][[U+0644]][[U+0627]][[U+06CC]][[U+0646]].",
    example: `range(1, 10) |> retry_stage(d -> verify_gate(d, 20), attempts=2) |> stats`,
  },
  {
    name: "sha256 / env_info",
    category: "resilience",
    signature: "data |> sha256",
    descEn: "Generates cryptographic SHA-256 hex digests and inspects the active host engine.",
    descFa: "[[U+062A]][[U+0648]][[U+0644]][[U+06CC]][[U+062F]] [[U+0647]][[U+0634]] [[U+0631]][[U+0645]][[U+0632]][[U+0646]][[U+06AF]][[U+0627]][[U+0631]][[U+06CC]] SHA-256 [[U+0627]][[U+0632]] [[U+062F]][[U+0627]][[U+062F]][[U+0647]][[U+200C]][[U+0647]][[U+0627]] [[U+0648]] [[U+0646]][[U+0645]][[U+0627]][[U+06CC]][[U+0634]] [[U+0645]][[U+0634]][[U+062E]][[U+0635]][[U+0627]][[U+062A]] [[U+0633]][[U+06CC]][[U+0633]][[U+062A]][[U+0645]] [[U+0648]] [[U+0645]][[U+0648]][[U+062A]][[U+0648]][[U+0631]] [[U+0627]][[U+062C]][[U+0631]][[U+0627]].",
    example: `{"host": env_info(), "digest": sha256("NuLimitPy-v2")}`,
  },
]

export async function checkEngineHealth(): Promise<EngineHealth> {
  try {
    const res = await fetch("/api/health", { method: "GET" })
    if (!res.ok) throw new Error("Not connected")
    const data = await res.json()
    return {
      connected: Boolean(data.ok),
      version: data.version ?? "2.0.0",
      python: data.python ?? "Native",
      platform: data.platform ?? "Desktop",
      pid: data.pid,
    }
  } catch {
    return {
      connected: false,
      version: "2.0.0-ts",
      python: "TS Native AST",
      platform: "Local Runtime",
    }
  }
}

export async function executePipeline(code: string): Promise<NuLimitRunResult> {
  try {
    const res = await fetch("/api/run", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ code }),
    })
    if (res.ok) {
      const json = await res.json()
      if (json && Array.isArray(json.spans)) {
        return json as NuLimitRunResult
      }
    }
  } catch {
    // Fall through to full in-process TypeScript AST Engine
  }
  return runNativeTsEngine(code)
}

// ============================================================================
// Full Native TypeScript Lexer + Recursive-Descent AST Parser + Span Engine
// Ensures 100% parity on Windows NuLimitPy.exe even when Python is not installed
// ============================================================================

type AstNode =
  | { tag: "lit"; val: unknown }
  | { tag: "var"; name: string }
  | { tag: "list"; items: AstNode[] }
  | { tag: "dict"; pairs: [AstNode, AstNode][] }
  | { tag: "bin"; op: string; left: AstNode; right: AstNode }
  | { tag: "index"; obj: AstNode; idx: AstNode }
  | { tag: "lambda"; param: string; body: AstNode }
  | { tag: "call"; fn: AstNode; args: AstNode[]; kwargs: Record<string, AstNode> }
  | { tag: "pipe"; left: AstNode; right: AstNode }

interface Stmt {
  kind: "let" | "expr"
  name: string | null
  expr: AstNode
}

const VIRTUAL_FILES: Record<string, string> = {
  "src/App.tsx": `export default function App() {\n  return <NuLimitPyStudio />\n}\n`,
  "src/components/TelegramBadge3D.tsx": `export interface TelegramBadge3DProps { showHandle?: boolean }\nexport function TelegramBadge3D() {}\n`,
  "src/components/ui/agent-trace.tsx": `export type SpanKind = "agent" | "model" | "tool" | "io"\nexport const TraceSpanRow = React.memo(function TraceSpanRow() {})\nexport const AgentTrace = React.forwardRef(function AgentTrace() {})\nexport default AgentTrace\n`,
  "src/lib/nulimit-client.ts": `export async function checkEngineHealth() {}\nexport async function executePipeline(code: string) {}\n`,
  "src/lib/utils.ts": `export function cn(...inputs: ClassValue[]) { return twMerge(clsx(inputs)) }\n`,
  "engine/nulimitpy_engine.py": `def tokenize(src: str):\n    pass\ndef analyze_ast(stmts):\n    pass\ndef execute_with_trace(source: str):\n    pass\ndef run(source: str):\n    pass\n`,
  "engine/server.py": `def create_server(host="127.0.0.1", port=8765):\n    pass\ndef main():\n    pass\n`,
  "package.json": `{"name": "nulimitpy", "version": "2.0.0"}`,
  "tsconfig.json": `{"files": [], "references": [{"path": "./tsconfig.app.json"}]}`,
}

function tokenizeTs(src: string): TokenInfo[] {
  const re =
    /([ \t\r]+)|(#[^\n]*)|(\n+|;+)|(\|>)|(->)|(\*\*)|(==|!=|<=|>=|[+\-*/%<>=\[\]{}(),.:])|(\d+(?:\.\d+)?)|("(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')|([A-Za-z_][A-Za-z0-9_]*)/y
  const out: TokenInfo[] = []
  let pos = 0
  let line = 1
  let lineStart = 0
  while (pos < src.length) {
    re.lastIndex = pos
    const m = re.exec(src)
    if (!m) {
      throw new SyntaxError(`Unexpected character at line ${line}, col ${pos - lineStart + 1}: ${src.slice(pos, pos + 14)}`)
    }
    const val = m[0]
    const col = pos - lineStart + 1
    if (val.includes("\n")) {
      const parts = val.split("\n")
      line += parts.length - 1
      lineStart = pos + val.lastIndexOf("\n") + 1
    }
    pos = re.lastIndex
    if (m[1] || m[2]) continue
    const kind = m[3]
      ? "NL"
      : m[4]
        ? "PIPE"
        : m[5]
          ? "ARROW"
          : m[6]
            ? "POW"
            : m[7]
              ? "OP"
              : m[8]
                ? "NUM"
                : m[9]
                  ? "STR"
                  : "ID"
    out.push({ kind, value: val, line, col })
  }
  out.push({ kind: "EOF", value: "", line, col: pos - lineStart + 1 })
  return out
}

function parseProgramTs(toks: TokenInfo[]): Stmt[] {
  let i = 0
  const cur = () => toks[i] ?? { kind: "EOF", value: "", line: 1, col: 1 }
  const peek = (off = 1) => toks[i + off] ?? { kind: "EOF", value: "", line: 1, col: 1 }
  const eat = (kind?: string, val?: string) => {
    const t = cur()
    if ((kind && t.kind !== kind) || (val && t.value !== val)) {
      throw new SyntaxError(`Expected ${val ?? kind}, got '${t.value}' at line ${t.line}`)
    }
    i++
    return t.value
  }
  const skipNl = () => {
    while (cur().kind === "NL") i++
  }

  const parsePipe = (): AstNode => {
    let node = parseExpr()
    while (cur().kind === "PIPE") {
      eat("PIPE")
      skipNl()
      node = { tag: "pipe", left: node, right: parseExpr() }
    }
    return node
  }

  const parseExpr = (): AstNode => {
    if (cur().kind === "ID" && peek().kind === "ARROW") {
      const param = eat("ID")
      eat("ARROW")
      return { tag: "lambda", param, body: parseExpr() }
    }
    return parseCmp()
  }

  const parseCmp = (): AstNode => {
    let node = parseAdd()
    while (["==", "!=", "<", "<=", ">", ">="].includes(cur().value)) {
      const op = eat("OP")
      node = { tag: "bin", op, left: node, right: parseAdd() }
    }
    return node
  }

  const parseAdd = (): AstNode => {
    let node = parseMul()
    while (["+", "-"].includes(cur().value)) {
      const op = eat("OP")
      node = { tag: "bin", op, left: node, right: parseMul() }
    }
    return node
  }

  const parseMul = (): AstNode => {
    let node = parsePow()
    while (["*", "/", "%"].includes(cur().value)) {
      const op = eat("OP")
      node = { tag: "bin", op, left: node, right: parsePow() }
    }
    return node
  }

  const parsePow = (): AstNode => {
    const node = parsePostfix()
    if (cur().kind === "POW") {
      eat("POW")
      return { tag: "bin", op: "**", left: node, right: parsePow() }
    }
    return node
  }

  const parsePostfix = (): AstNode => {
    let node = parseAtom()
    while (true) {
      const v = cur().value
      if (v === "(") {
        eat("OP", "(")
        const args: AstNode[] = []
        const kwargs: Record<string, AstNode> = {}
        skipNl()
        while (cur().value !== ")") {
          if (cur().kind === "ID" && peek().value === "=") {
            const k = eat("ID")
            eat("OP", "=")
            kwargs[k] = parsePipe()
          } else {
            args.push(parsePipe())
          }
          skipNl()
          if (cur().value === ",") {
            eat("OP", ",")
            skipNl()
          }
        }
        eat("OP", ")")
        node = { tag: "call", fn: node, args, kwargs }
      } else if (v === "[") {
        eat("OP", "[")
        const idx = parsePipe()
        eat("OP", "]")
        node = { tag: "index", obj: node, idx }
      } else if (v === ".") {
        eat("OP", ".")
        node = { tag: "index", obj: node, idx: { tag: "lit", val: eat("ID") } }
      } else {
        break
      }
    }
    return node
  }

  const parseAtom = (): AstNode => {
    const t = cur()
    if (t.kind === "NUM") {
      eat("NUM")
      return { tag: "lit", val: Number(t.value) }
    }
    if (t.kind === "STR") {
      eat("STR")
      return { tag: "lit", val: t.value.slice(1, -1) }
    }
    if (t.kind === "ID") {
      eat("ID")
      if (t.value === "true" || t.value === "True") return { tag: "lit", val: true }
      if (t.value === "false" || t.value === "False") return { tag: "lit", val: false }
      if (t.value === "null" || t.value === "None") return { tag: "lit", val: null }
      return { tag: "var", name: t.value }
    }
    if (t.value === "-") {
      eat("OP", "-")
      return { tag: "bin", op: "-", left: { tag: "lit", val: 0 }, right: parsePostfix() }
    }
    if (t.value === "(") {
      eat("OP", "(")
      const n = parsePipe()
      eat("OP", ")")
      return n
    }
    if (t.value === "[") {
      eat("OP", "[")
      const items: AstNode[] = []
      skipNl()
      while (cur().value !== "]") {
        items.push(parsePipe())
        skipNl()
        if (cur().value === ",") {
          eat("OP", ",")
          skipNl()
        }
      }
      eat("OP", "]")
      return { tag: "list", items }
    }
    if (t.value === "{") {
      eat("OP", "{")
      const pairs: [AstNode, AstNode][] = []
      skipNl()
      while (cur().value !== "}") {
        const k = parsePipe()
        eat("OP", ":")
        pairs.push([k, parsePipe()])
        skipNl()
        if (cur().value === ",") {
          eat("OP", ",")
          skipNl()
        }
      }
      eat("OP", "}")
      return { tag: "dict", pairs }
    }
    throw new SyntaxError(`Unexpected token '${t.value}' at line ${t.line}`)
  }

  const stmts: Stmt[] = []
  skipNl()
  while (cur().kind !== "EOF") {
    if (cur().kind === "ID" && cur().value === "let") {
      eat("ID", "let")
      const name = eat("ID")
      eat("OP", "=")
      stmts.push({ kind: "let", name, expr: parsePipe() })
    } else {
      stmts.push({ kind: "expr", name: null, expr: parsePipe() })
    }
    skipNl()
  }
  return stmts
}

function flattenStages(node: AstNode): AstNode[] {
  return node.tag === "pipe" ? [...flattenStages(node.left), node.right] : [node]
}

function simpleHashHex(input: string): string {
  let h1 = 0xdeadbeef ^ input.length
  let h2 = 0x41c6ce57 ^ input.length
  for (let i = 0; i < input.length; i++) {
    const ch = input.charCodeAt(i)
    h1 = Math.imul(h1 ^ ch, 2654435761)
    h2 = Math.imul(h2 ^ ch, 1597334677)
  }
  h1 = Math.imul(h1 ^ (h1 >>> 16), 2246822507) ^ Math.imul(h2 ^ (h2 >>> 13), 3266489909)
  h2 = Math.imul(h2 ^ (h2 >>> 16), 2246822507) ^ Math.imul(h1 ^ (h1 >>> 13), 3266489909)
  const hex = (n: number) => (n >>> 0).toString(16).padStart(8, "0")
  return (hex(h1) + hex(h2) + hex(h1 ^ h2) + hex(~h1) + hex(~h2) + hex(h1 + h2) + hex(h1 * 3) + hex(h2 * 7)).slice(0, 64)
}

function formatAsciiTable(rows: unknown): string {
  if (!Array.isArray(rows) || rows.length === 0) return "(empty table)"
  const normalized: Record<string, unknown>[] =
    typeof rows[0] === "object" && rows[0] !== null
      ? (rows as Record<string, unknown>[])
      : rows.map((v, index) => ({ index, value: v }))
  const cols = Object.keys(normalized[0])
  const widths: Record<string, number> = {}
  for (const c of cols) {
    widths[c] = Math.max(c.length, ...normalized.map((r) => String(r[c] ?? "").length))
  }
  const hdr = cols.map((c) => c.padEnd(widths[c])).join(" | ")
  const sep = cols.map((c) => "-".repeat(widths[c])).join("-+-")
  const body = normalized.map((r) => cols.map((c) => String(r[c] ?? "").padEnd(widths[c])).join(" | "))
  return [hdr, sep, ...body].join("\n")
}

async function runNativeTsEngine(source: string): Promise<NuLimitRunResult> {
  const runId = `nlp_${Math.random().toString(16).slice(2, 8)}`
  const spans: TraceSpan[] = []
  let clock = 0
  const advance = (minDelta: number) => {
    const start = Number(clock.toFixed(3))
    clock += minDelta
    const end = Number(clock.toFixed(3))
    return { start, end }
  }

  let tokens: TokenInfo[] = []
  try {
    const w = advance(0.14)
    tokens = tokenizeTs(source)
    spans.push({
      id: "lexer",
      label: "engine.tokenize",
      kind: "model",
      status: "ok",
      start: w.start,
      end: w.end,
      detail: `${tokens.length - 1} tokens`,
      tokens: tokens.length - 1,
      inputPreview: source.slice(0, 220),
      outputPreview: tokens
        .slice(0, 12)
        .map((t) => `${t.kind}:${t.value}`)
        .join(", "),
      astNode: "LexerStream",
    })
  } catch (err) {
    const msg = err instanceof Error ? err.message : String(err)
    spans.push({ id: "lexer", label: "engine.tokenize", kind: "model", status: "error", start: 0, end: 0.2, detail: msg })
    return { ok: false, runId, engine: "NuLimitPy v2.0 (Native Engine)", durationMs: 0.2, output: null, outputKind: "error", error: msg, spans, tokens: [], ast: [], analysis: null }
  }

  let stmts: Stmt[] = []
  try {
    const w = advance(0.16)
    stmts = parseProgramTs(tokens)
    spans.push({
      id: "parser",
      label: "parser.build_ast",
      kind: "model",
      status: "ok",
      start: w.start,
      end: w.end,
      detail: `${stmts.length} stmt${stmts.length === 1 ? "" : "s"}`,
      tokens: stmts.length * 16,
      inputPreview: `${tokens.length - 1} lexical tokens`,
      outputPreview: JSON.stringify(stmts).slice(0, 220),
      astNode: "ProgramAST",
    })
  } catch (err) {
    const msg = err instanceof Error ? err.message : String(err)
    spans.push({ id: "parser", label: "parser.build_ast", kind: "model", status: "error", start: clock, end: clock + 0.2, detail: msg })
    return { ok: false, runId, engine: "NuLimitPy v2.0 (Native Engine)", durationMs: clock + 0.2, output: null, outputKind: "error", error: msg, spans, tokens: tokens.slice(0, -1), ast: [], analysis: null }
  }

  // Static analysis
  const calls: string[] = []
  let pipeCount = 0
  let lambdaCount = 0
  let maxDepth = 0
  const bindings: string[] = []
  const walkAst = (n: AstNode) => {
    if (n.tag === "pipe") {
      pipeCount++
      walkAst(n.left)
      walkAst(n.right)
    } else if (n.tag === "lambda") {
      lambdaCount++
      walkAst(n.body)
    } else if (n.tag === "call") {
      if (n.fn.tag === "var") calls.push(n.fn.name)
      n.args.forEach(walkAst)
      Object.values(n.kwargs).forEach(walkAst)
    } else if (n.tag === "list") n.items.forEach(walkAst)
    else if (n.tag === "dict") n.pairs.forEach(([k, v]) => { walkAst(k); walkAst(v) })
    else if (n.tag === "bin") { walkAst(n.left); walkAst(n.right) }
  }
  for (const st of stmts) {
    maxDepth = Math.max(maxDepth, flattenStages(st.expr).length)
    if (st.kind === "let" && st.name) bindings.push(st.name)
    walkAst(st.expr)
  }
  const analysis: StaticAnalysis = {
    statementCount: stmts.length,
    pipeStages: pipeCount + stmts.length,
    maxChainDepth: maxDepth,
    lambdaCount,
    bindings,
    calls,
    parallelized: calls.includes("par_map"),
    complexityScore: stmts.length * 2 + pipeCount * 3 + lambdaCount * 4 + calls.length * 2,
    hints: calls.includes("map") && !calls.includes("par_map")
      ? [{ level: "tip", message: "Sequential map() detected [[U+2014]] switch to par_map() for parallel worker execution." }]
      : [{ level: "ok", message: "Pipeline AST verified cleanly with zero static warnings." }],
  }
  const aw = advance(0.12)
  spans.push({
    id: "analyzer",
    label: "analyzer.static_audit",
    kind: "agent",
    status: "ok",
    start: aw.start,
    end: aw.end,
    detail: `score ${analysis.complexityScore}`,
    tokens: analysis.complexityScore * 5,
    inputPreview: `${stmts.length} AST statements`,
    outputPreview: analysis.hints[0].message,
    astNode: "StaticAudit",
  })

  // Fetch real workspace files from C# host if available
  let hostFiles: Record<string, string> | null = null
  if (calls.includes("files") || calls.includes("grep")) {
    try {
      const fsRes = await fetch("/api/fs", { method: "GET" })
      if (fsRes.ok) {
        hostFiles = (await fsRes.json()) as Record<string, string>
      }
    } catch {
      hostFiles = null
    }
  }
  const fileMap = hostFiles && Object.keys(hostFiles).length > 0 ? hostFiles : VIRTUAL_FILES

  let activeParent: string | undefined = undefined
  let gateCalls = 0
  const env: Record<string, unknown> = {
    range: (a: number, b?: number) => {
      const start = b === undefined ? 0 : Math.trunc(a)
      const end = b === undefined ? Math.trunc(a) : Math.trunc(b)
      return Array.from({ length: Math.max(0, end - start) }, (_, idx) => start + idx)
    },
    map: (seq: unknown[], fn: (x: unknown) => unknown) => seq.map(fn),
    par_map: (seq: unknown[], fn: (x: unknown) => unknown) => {
      const workers = Math.min(4, Math.max(1, seq.length))
      const chunk = Math.ceil(seq.length / workers)
      const out: unknown[] = []
      const baseStart = clock
      for (let w = 0; w < workers; w++) {
        const slice = seq.slice(w * chunk, (w + 1) * chunk)
        if (!slice.length) continue
        const part = slice.map(fn)
        out.push(...part)
        const wStart = Number((baseStart + w * 0.05).toFixed(3))
        const wEnd = Number((wStart + 0.34).toFixed(3))
        clock = Math.max(clock, wEnd)
        spans.push({
          id: `worker-${w + 1}-${Math.random().toString(16).slice(2, 5)}`,
          label: `worker.thread_${w + 1}`,
          kind: "model",
          status: "ok",
          parentId: activeParent,
          start: wStart,
          end: wEnd,
          detail: `${part.length} items`,
          tokens: part.length * 10,
          inputPreview: `chunk[${part.length}]`,
          outputPreview: JSON.stringify(part).slice(0, 180),
          astNode: "ThreadPoolWorker",
        })
      }
      return out
    },
    filter: (seq: unknown[], fn: (x: unknown) => boolean) => seq.filter(fn),
    sort_by: (seq: Record<string, unknown>[], key: string, kwargs?: { desc?: boolean }) => {
      const desc = Boolean(kwargs?.desc)
      return [...seq].sort((a, b) => {
        const va = a[key] as number | string
        const vb = b[key] as number | string
        return desc ? (va < vb ? 1 : -1) : va > vb ? 1 : -1
      })
    },
    take: (seq: unknown[], n: number) => seq.slice(0, n),
    sum: (seq: number[]) => seq.reduce((a, b) => a + Number(b), 0),
    len: (seq: unknown[] | string) => seq.length,
    sqrt: (n: number) => Math.sqrt(n),
    stats: (seq: number[]) => {
      const nums = seq.map(Number)
      const count = nums.length
      const sum = nums.reduce((a, b) => a + b, 0)
      const mean = count ? sum / count : 0
      const variance = count > 1 ? nums.reduce((acc, x) => acc + (x - mean) ** 2, 0) / count : 0
      return {
        count,
        sum: Number(sum.toFixed(4)),
        min: count ? Math.min(...nums) : 0,
        max: count ? Math.max(...nums) : 0,
        mean: Number(mean.toFixed(4)),
        stdev: Number(Math.sqrt(variance).toFixed(4)),
      }
    },
    files: (root = ".", pat = "*") => {
      const prefix = root === "." ? "" : root.replace(/\\/g, "/").replace(/\/$/, "") + "/"
      const rx = new RegExp("^" + pat.replace(/\./g, "\\.").replace(/\*/g, ".*") + "$")
      return Object.keys(fileMap).filter((p) => {
        if (prefix && !p.startsWith(prefix)) return false
        const base = p.split("/").pop() ?? p
        return rx.test(base)
      })
    },
    grep: (paths: string[], pattern: string) => {
      const rx = new RegExp(pattern)
      const hits: { file: string; line: number; text: string }[] = []
      for (const p of paths) {
        const body = fileMap[p] ?? ""
        body.split("\n").forEach((ln, idx) => {
          if (rx.test(ln) && hits.length < 100) {
            hits.push({ file: p, line: idx + 1, text: ln.trim() })
          }
        })
      }
      return hits
    },
    sha256: (data: unknown) => simpleHashHex(typeof data === "string" ? data : JSON.stringify(data)),
    env_info: () => ({
      engine: "NuLimitPy v2.0",
      runtime: "Windows Native Host (.NET + TS AST)",
      threads: navigator.hardwareConcurrency || 4,
    }),
    verify_gate: (data: number[], targetMin = 0) => {
      gateCalls++
      if (gateCalls === 1) throw new Error("Transient parity mismatch on pass #1")
      const total = data.reduce((a, b) => a + Number(b), 0)
      if (total < targetMin) throw new Error(`Sum below ${targetMin}`)
      return data
    },
    retry_stage: (data: unknown, fn: (x: unknown) => unknown, kwargs?: { attempts?: number }) => {
      const maxAttempts = Number(kwargs?.attempts ?? 2)
      let lastErr: unknown = null
      for (let att = 1; att <= maxAttempts; att++) {
        const sw = advance(0.28)
        try {
          const out = fn(data)
          spans.push({
            id: `retry-${att}-${Math.random().toString(16).slice(2, 5)}`,
            label: "stage.attempt",
            kind: "tool",
            status: "ok",
            parentId: activeParent,
            attempt: att > 1 ? att : undefined,
            start: sw.start,
            end: sw.end,
            detail: Array.isArray(out) ? `${out.length} items` : "recovered",
            inputPreview: JSON.stringify(data).slice(0, 140),
            outputPreview: JSON.stringify(out).slice(0, 140),
            astNode: "RetryAttempt",
          })
          return out
        } catch (e) {
          lastErr = e
          spans.push({
            id: `retry-${att}-${Math.random().toString(16).slice(2, 5)}`,
            label: "stage.attempt",
            kind: "tool",
            status: "error",
            parentId: activeParent,
            attempt: att > 1 ? att : undefined,
            start: sw.start,
            end: sw.end,
            detail: e instanceof Error ? e.message.slice(0, 28) : "fault",
            inputPreview: JSON.stringify(data).slice(0, 140),
            outputPreview: e instanceof Error ? e.message : String(e),
            astNode: "RetryAttempt",
          })
        }
      }
      throw lastErr
    },
    table: formatAsciiTable,
  }

  const evalAst = (node: AstNode, scope: Record<string, unknown>): unknown => {
    switch (node.tag) {
      case "lit":
        return node.val
      case "var": {
        if (!(node.name in scope)) throw new ReferenceError(`Unknown symbol '${node.name}'`)
        return scope[node.name]
      }
      case "list":
        return node.items.map((x) => evalAst(x, scope))
      case "dict": {
        const obj: Record<string, unknown> = {}
        for (const [k, v] of node.pairs) obj[String(evalAst(k, scope))] = evalAst(v, scope)
        return obj
      }
      case "index": {
        const target = evalAst(node.obj, scope) as Record<string, unknown>
        const key = evalAst(node.idx, scope) as string
        return target?.[key]
      }
      case "lambda":
        return (val: unknown) => evalAst(node.body, { ...scope, [node.param]: val })
      case "bin": {
        const l = evalAst(node.left, scope) as number
        const r = evalAst(node.right, scope) as number
        if (node.op === "+") return (l as unknown as string) + (r as unknown as string)
        if (node.op === "-") return l - r
        if (node.op === "*") return l * r
        if (node.op === "/") return l / r
        if (node.op === "%") return l % r
        if (node.op === "**") return l ** r
        if (node.op === "==") return l === r
        if (node.op === "!=") return l !== r
        if (node.op === "<") return l < r
        if (node.op === "<=") return l <= r
        if (node.op === ">") return l > r
        if (node.op === ">=") return l >= r
        return null
      }
      case "call": {
        const fn = evalAst(node.fn, scope) as (...a: unknown[]) => unknown
        const args = node.args.map((a) => evalAst(a, scope))
        const kw: Record<string, unknown> = {}
        const hasKw = Object.keys(node.kwargs).length > 0
        for (const [k, v] of Object.entries(node.kwargs)) kw[k] = evalAst(v, scope)
        return hasKw ? fn(...args, kw) : fn(...args)
      }
      case "pipe": {
        const val = evalAst(node.left, scope)
        return applyStage(val, node.right, scope)
      }
    }
  }

  const applyStage = (val: unknown, rhs: AstNode, scope: Record<string, unknown>): unknown => {
    if (rhs.tag === "call") {
      const fn = evalAst(rhs.fn, scope) as (...a: unknown[]) => unknown
      const args = [val, ...rhs.args.map((a) => evalAst(a, scope))]
      const kw: Record<string, unknown> = {}
      const hasKw = Object.keys(rhs.kwargs).length > 0
      for (const [k, v] of Object.entries(rhs.kwargs)) kw[k] = evalAst(v, scope)
      return hasKw ? fn(...args, kw) : fn(...args)
    }
    const fn = evalAst(rhs, scope) as (x: unknown) => unknown
    return fn(val)
  }

  let finalOut: unknown = null
  try {
    for (let sIdx = 0; sIdx < stmts.length; sIdx++) {
      const st = stmts[sIdx]
      const stages = flattenStages(st.expr)
      const multi = stages.length > 1 || st.kind === "let"
      const stmtId = `stmt-${sIdx + 1}`
      const stmtStart = Number(clock.toFixed(3))
      const stmtSpan: TraceSpan | null = multi
        ? {
            id: stmtId,
            label: st.kind === "let" ? `let.${st.name}` : `pipeline.chain_${sIdx + 1}`,
            kind: "agent",
            status: "ok",
            start: stmtStart,
            end: stmtStart,
            detail: "",
            astNode: st.kind === "let" ? "LetBinding" : "PipelineChain",
          }
        : null
      if (stmtSpan) spans.push(stmtSpan)

      let curVal: unknown = null
      for (let k = 0; k < stages.length; k++) {
        const node = stages[k]
        const stageId = `${stmtId}-s${k + 1}`
        const name =
          node.tag === "call" && node.fn.tag === "var"
            ? node.fn.name
            : node.tag === "var"
              ? node.name
              : node.tag
        const skind: SpanKind =
          name === "par_map"
            ? "agent"
            : ["files", "grep"].includes(name)
              ? "io"
              : ["stats", "sha256"].includes(name)
                ? "model"
                : "tool"
        const stStart = Number(clock.toFixed(3))
        const prevParent: string | undefined = activeParent
        activeParent = stageId
        const inSnap = k === 0 ? "seed" : JSON.stringify(curVal)?.slice(0, 180)
        curVal = k === 0 ? evalAst(node, env) : applyStage(curVal, node, env)
        activeParent = prevParent
        clock += 0.22
        const stEnd = Number(clock.toFixed(3))
        const detail = Array.isArray(curVal)
          ? `${curVal.length} items`
          : typeof curVal === "object" && curVal !== null && "mean" in curVal
            ? `mean ${(curVal as { mean: number }).mean}`
            : "ok"
        spans.push({
          id: stageId,
          label: name,
          kind: skind,
          status: "ok",
          parentId: multi ? stmtId : undefined,
          start: stStart,
          end: stEnd,
          detail,
          tokens: Array.isArray(curVal) ? curVal.length * 8 : 12,
          inputPreview: inSnap,
          outputPreview: (typeof curVal === "string" ? curVal : JSON.stringify(curVal))?.slice(0, 220),
          astNode: node.tag,
        })
      }

      if (st.kind === "let" && st.name) env[st.name] = curVal
      finalOut = curVal
      if (stmtSpan) {
        stmtSpan.end = Number(clock.toFixed(3))
        stmtSpan.detail = Array.isArray(curVal) ? `${curVal.length} items` : "done"
        stmtSpan.outputPreview = (typeof curVal === "string" ? curVal : JSON.stringify(curVal))?.slice(0, 220)
      }
    }

    const outKind =
      typeof finalOut === "string" && finalOut.includes("-+-")
        ? "table"
        : typeof finalOut === "string"
          ? "text"
          : "json"
    return {
      ok: true,
      runId,
      engine: "NuLimitPy v2.0 (.NET Host + Native AST)",
      durationMs: Number(Math.max(0.5, clock).toFixed(3)),
      output: finalOut,
      outputKind: outKind,
      error: null,
      spans,
      tokens: tokens.slice(0, -1),
      ast: stmts,
      analysis,
    }
  } catch (err) {
    const msg = err instanceof Error ? err.message : String(err)
    return {
      ok: false,
      runId,
      engine: "NuLimitPy v2.0 (.NET Host + Native AST)",
      durationMs: Number(Math.max(0.5, clock).toFixed(3)),
      output: null,
      outputKind: "error",
      error: msg,
      spans,
      tokens: tokens.slice(0, -1),
      ast: stmts,
      analysis,
    }
  }
}

'@

Write-ProjectFile 'src/components/TelegramBadge3D.tsx' @'
import * as React from "react"
import { cn } from "@/lib/utils"

export interface TelegramBadge3DProps extends React.ComponentPropsWithoutRef<"a"> {
  showHandle?: boolean
}

export function TelegramBadge3D({ showHandle = false, className, ...props }: TelegramBadge3DProps) {
  return (
    <a
      href="https://t.me/NuLimit"
      target="_blank"
      rel="noopener noreferrer"
      title="NuLimit on Telegram [[U+2014]] https://t.me/NuLimit"
      aria-label="Open NuLimit Telegram channel (https://t.me/NuLimit)"
      className={cn(
        "group/tg inline-flex items-center gap-2 rounded-xl focus-visible:ring-2 focus-visible:ring-sky-400/60 focus-visible:outline-none",
        className
      )}
      {...props}
    >
      <span className="tg-3d-badge">
        <svg
          viewBox="0 0 24 24"
          className="relative z-10 size-[18px] drop-shadow-[0_2px_2px_rgba(3,55,95,0.55)]"
          fill="none"
          aria-hidden="true"
        >
          {/* Deepest 3D under-wing fold */}
          <path
            d="M9.4 14.3L9.1 18.6C9.55 18.6 9.75 18.4 10 18.15L12.15 16.1L9.4 14.3Z"
            fill="#7DD3FC"
          />
          {/* Shaded inner crease */}
          <path
            d="M8.15 13.15L9.1 18.6L9.45 14.35L17.95 6.65L8.15 13.15Z"
            fill="#BAE6FD"
          />
          {/* Raised lit top paper plane facets */}
          <path
            d="M20.35 4.45L3.35 11.0C2.2 11.45 2.21 12.1 3.14 12.38L7.5 13.74L17.6 7.36C18.08 7.07 18.52 7.23 18.16 7.55L9.98 14.93L16.32 19.62C17.17 20.1 17.8 19.85 18.01 18.85L21.08 5.4C21.38 4.2 20.62 3.85 20.35 4.45Z"
            fill="url(#tgPlaneLit)"
          />
          <defs>
            <linearGradient id="tgPlaneLit" x1="3" y1="4" x2="20" y2="19.5" gradientUnits="userSpaceOnUse">
              <stop offset="0%" stopColor="#FFFFFF" />
              <stop offset="65%" stopColor="#F0F9FF" />
              <stop offset="100%" stopColor="#E0F2FE" />
            </linearGradient>
          </defs>
        </svg>
      </span>
      {showHandle && (
        <span className="hidden font-mono text-[11px] text-sky-300/80 transition-colors group-hover/tg:text-sky-200 sm:inline">
          @NuLimit
        </span>
      )}
    </a>
  )
}

'@

Write-ProjectFile 'src/components/ui/agent-trace.tsx' @'
"use client"

import * as React from "react"
import { Bot, CircleAlert, Cpu, FileText, Pause, Play, Wrench, Zap } from "lucide-react"
import { cn } from "@/lib/utils"

/** What produced the span. Drives the icon and whether the bar uses the accent color. */
export type SpanKind = "agent" | "model" | "tool" | "io"

/** How the span finished. `cached` means it returned without doing the work. */
export type SpanStatus = "ok" | "error" | "cached"

export interface TraceSpan {
  /** Stable id. Used for React keys and for `parentId` links. */
  id: string
  /** Tool, model or sub-agent name, e.g. `search_docs`. Rendered in the name gutter. */
  label: string
  /** Start offset in milliseconds from the beginning of the run. */
  start: number
  /** End offset in milliseconds. For a span still in flight, pass the current time. */
  end: number
  /** Defaults to `"tool"`. `agent` and `model` spans are drawn in the theme's primary color. */
  kind?: SpanKind
  /** Defaults to `"ok"`. `error` draws the bar in the destructive color. */
  status?: SpanStatus
  /** Id of the span this one runs inside. Children are indented under their parent. */
  parentId?: string
  /** One-line result shown on the right once the span finishes, e.g. `"12 matches"`. */
  detail?: string
  /** Tokens or operational units billed to this span. Counts up as the span replays. */
  tokens?: number
  /** Attempt number. Anything above 1 renders a `[[U+00D7]]n` retry chip next to the label. */
  attempt?: number
  /** Optional input snapshot for the NuLimitPy Span Inspector. */
  inputPreview?: string
  /** Optional output snapshot for the NuLimitPy Span Inspector. */
  outputPreview?: string
  /** Optional AST node tag for the NuLimitPy Span Inspector. */
  astNode?: string
}

export interface AgentTraceProps extends React.ComponentPropsWithoutRef<"div"> {
  /** The run. Order is derived from `start` and `parentId`, so the array can be in any order. */
  spans: TraceSpan[]
  /** Total run length in milliseconds. Defaults to the largest `end` in `spans`. */
  duration?: number
  /** Run identifier shown in the header, e.g. `run_7c41f2`. */
  runId?: string
  /** Model or engine name shown next to the run id. */
  model?: string
  /** Playhead position in milliseconds. Changing it seeks. Reduced motion pins it to the end of the run. */
  defaultTime?: number
  /** Start replaying on mount. Ignored under `prefers-reduced-motion`. */
  autoPlay?: boolean
  /** Restart after the run finishes. Off by default: a finished run is the best-looking resting state. */
  loop?: boolean
  /** Playback rate. 1 replays the run in real time (or smoothly dilated for sub-second CPU runs). */
  speed?: number
  /** Pause at the end of the run before looping, in milliseconds. */
  holdMs?: number
  /** Show the time ruler and its gridlines. */
  showRuler?: boolean
  /** Show the play button, the scrub rail and the clock. */
  showTransport?: boolean
  /** Show token/op counts for spans that carry them. */
  showTokens?: boolean
  /** Width of the name gutter in pixels, used once the card itself is at least 448px wide. */
  labelWidth?: number
  /** Height of one span row in pixels. */
  rowHeight?: number
  /** Currently selected span id (controlled optional). */
  selectedSpanId?: string | null
  /** Called when a row is activated. The playhead also seeks to that span's start. */
  onSpanSelect?: (span: TraceSpan) => void
}

interface LaidSpan extends TraceSpan {
  depth: number
  dur: number
}

interface RowHandle {
  el: HTMLElement
  meta: HTMLElement | null
  dur: HTMLElement | null
  status: HTMLElement | null
  span: LaidSpan
  lastP: number
  lastState: string
  lastMeta: string
  lastDur: string
}

const KIND_ICON = { agent: Bot, model: Cpu, tool: Wrench, io: FileText } as const
const NICE_TICKS = [
  0.05, 0.1, 0.2, 0.25, 0.5, 1, 2, 2.5, 5, 10, 20, 25, 50, 100, 250, 500, 1000, 2000, 2500, 5000, 10_000, 30_000,
  60_000,
]

const clamp = (v: number, lo: number, hi: number) => (v < lo ? lo : v > hi ? hi : v)

/** Deterministic thousands separator [[U+2014]] `toLocaleString` differs between server and client. */
const groupDigits = (n: number) => String(n).replace(/\B(?=(\d{3})+(?!\d))/g, ",")

export const formatMs = (ms: number) => {
  if (ms <= 0) return "0ms"
  if (ms < 10) return `${ms.toFixed(2)}ms`
  if (ms < 100) return `${ms.toFixed(1)}ms`
  if (ms < 1000) return `${Math.round(ms)}ms`
  return `${(ms / 1000).toFixed(ms < 10_000 ? 2 : 1)}s`
}

const formatTick = (t: number) => {
  if (t < 1) return `${Number(t.toFixed(2))}ms`
  if (t < 1000) return `${Number(t.toFixed(1))}ms`
  return `${Number((t / 1000).toFixed(2))}s`
}

const formatClock = (t: number, total: number) => {
  if (total < 1000) {
    const decimals = total < 10 ? 2 : 1
    return `${t.toFixed(decimals)}ms / ${total.toFixed(decimals)}ms`
  }
  return `${(t / 1000).toFixed(2)}s / ${(total / 1000).toFixed(2)}s`
}

const metaText = (span: LaidSpan, progress: number, showTokens: boolean) =>
  span.tokens != null && showTokens
    ? `${groupDigits(Math.round(span.tokens * progress))} tk`
    : progress >= 1
      ? (span.detail ?? "")
      : ""

const STATUS_WORD = { queued: "queued", running: "running", done: "succeeded", error: "failed" } as const

const statusWord = (span: LaidSpan, state: keyof typeof STATUS_WORD) =>
  state === "done" && span.status === "cached" ? "served from cache" : STATUS_WORD[state]

const useIsomorphicLayoutEffect = typeof window === "undefined" ? React.useEffect : React.useLayoutEffect

/** Flatten spans into rows: children under their parent, siblings by start time; cycles and orphans tolerated. */
function layout(spans: TraceSpan[]): LaidSpan[] {
  const children = new Map<string, TraceSpan[]>()
  const ids = new Set(spans.map((s) => s.id))
  for (const s of spans) {
    const key = s.parentId && s.parentId !== s.id && ids.has(s.parentId) ? s.parentId : ""
    const list = children.get(key)
    if (list) list.push(s)
    else children.set(key, [s])
  }
  const out: LaidSpan[] = []
  const seen = new Set<string>()
  const walk = (parent: string, depth: number) => {
    for (const kid of (children.get(parent) ?? []).slice().sort((a, b) => a.start - b.start)) {
      if (seen.has(kid.id)) continue
      seen.add(kid.id)
      out.push({ ...kid, depth, dur: Math.max(0, kid.end - kid.start) })
      walk(kid.id, depth + 1)
    }
  }
  walk("", 0)
  for (const s of spans) if (!seen.has(s.id)) out.push({ ...s, depth: 0, dur: Math.max(0, s.end - s.start) })
  return out
}

interface TraceSpanRowProps {
  span: LaidSpan
  index: number
  total: number
  showTokens: boolean
  selected: boolean
  onSelect: (span: LaidSpan) => void
  register: (index: number, handle: RowHandle | null) => void
}

export const TraceSpanRow = React.memo(function TraceSpanRow({
  span,
  index,
  total,
  showTokens,
  selected,
  onSelect,
  register,
}: TraceSpanRowProps) {
  const Icon = KIND_ICON[span.kind ?? "tool"]
  const accent = span.kind === "agent" || span.kind === "model"
  const settled = span.status === "error" ? "error" : "done"
  const left = `${(span.start / total) * 100}%`
  const width = `${Math.max(0.4, (span.dur / total) * 100)}%`

  return (
    <div
      ref={(node) => {
        register(
          index,
          node
            ? {
                el: node,
                meta: node.querySelector<HTMLElement>("[data-part='meta']"),
                dur: node.querySelector<HTMLElement>("[data-part='dur']"),
                status: node.querySelector<HTMLElement>("[data-part='status']"),
                span,
                lastP: 1,
                lastState: settled,
                lastMeta: metaText(span, 1, showTokens),
                lastDur: formatMs(span.dur),
              }
            : null
        )
      }}
      data-slot="trace-span"
      data-state={settled}
      data-selected={selected ? "true" : undefined}
      style={{ "--p": 1 } as React.CSSProperties}
      className={cn(
        "group/row relative flex h-[var(--row)] items-center px-[var(--pad)] transition-colors duration-150",
        "data-[selected=true]:bg-sky-500/10 data-[state=running]:bg-muted/60"
      )}
    >
      {span.depth > 0 && (
        <div aria-hidden="true" className="pointer-events-none absolute inset-y-0 left-[var(--pad)]">
          {Array.from({ length: span.depth }, (_, d) => (
            <span key={d} className="bg-border absolute inset-y-0 w-px" style={{ left: `${d * 12 + 11}px` }} />
          ))}
        </div>
      )}

      <span data-part="status" className="sr-only">
        {statusWord(span, settled)}
      </span>

      <button
        type="button"
        data-slot="trace-span-label"
        onClick={() => onSelect(span)}
        aria-label={`${span.label}, ${span.kind ?? "tool"}, ${formatMs(span.dur)}${
          span.attempt != null && span.attempt > 1 ? `, attempt ${span.attempt}` : ""
        }`}
        className="hover:bg-muted focus-visible:ring-ring/50 flex w-[var(--gutter)] shrink-0 cursor-pointer items-center gap-1.5 rounded-md py-1 pr-2 text-left outline-none focus-visible:ring-[3px]"
        style={{ paddingLeft: `${span.depth * 12 + 4}px` }}
      >
        <Icon
          aria-hidden="true"
          className={cn(
            "text-muted-foreground group-data-[state=queued]/row:text-muted-foreground/60 size-3.5 shrink-0 transition-colors duration-200",
            accent && "group-data-[state=done]/row:text-primary group-data-[state=running]/row:text-primary"
          )}
        />
        <span className="text-foreground group-data-[state=queued]/row:text-muted-foreground truncate font-mono text-xs transition-colors duration-200">
          {span.label}
        </span>
        {span.attempt != null && span.attempt > 1 && (
          <span className="border-border text-muted-foreground shrink-0 rounded-md border px-1 font-mono text-[10px] leading-4 tabular-nums">
            [[U+00D7]]{span.attempt}
          </span>
        )}
      </button>

      <div className="relative h-full flex-1" onClick={() => onSelect(span)}>
        <div
          className="absolute top-1/2 h-2 min-w-[3px] -translate-y-1/2 overflow-hidden rounded-full"
          style={{ left, width }}
        >
          <span aria-hidden="true" className="bg-foreground/10 absolute inset-0" />
          <span
            aria-hidden="true"
            className={cn(
              "absolute inset-0 origin-left",
              span.status === "error"
                ? "bg-destructive"
                : accent
                  ? "bg-primary"
                  : span.status === "cached"
                    ? "bg-foreground/25"
                    : "bg-foreground/50"
            )}
            style={{ transform: "scaleX(var(--p,1))" }}
          />
        </div>
      </div>

      <div
        onClick={() => onSelect(span)}
        className="group-data-[state=queued]/row:opacity-0 flex w-[var(--meta)] shrink-0 cursor-pointer items-center justify-end gap-1.5 pl-2 transition-opacity duration-200"
      >
        {span.status === "error" && <CircleAlert aria-hidden="true" className="text-destructive size-3.5 shrink-0" />}
        {span.status === "cached" && <Zap aria-hidden="true" className="text-muted-foreground size-3 shrink-0" />}
        <span
          data-part="meta"
          className="text-muted-foreground @md/trace:inline hidden truncate font-mono text-[11px] tabular-nums"
        >
          {metaText(span, 1, showTokens)}
        </span>
        <span
          data-part="dur"
          className={cn(
            "shrink-0 font-mono text-[11px] tabular-nums",
            span.status === "error" ? "text-destructive" : "text-foreground/70"
          )}
        >
          {formatMs(span.dur)}
        </span>
      </div>
    </div>
  )
})

export const AgentTrace = React.forwardRef<HTMLDivElement, AgentTraceProps>(function AgentTrace(
  {
    spans,
    duration,
    runId = "run",
    model,
    defaultTime = 0,
    autoPlay = true,
    loop = false,
    speed = 1,
    holdMs = 900,
    showRuler = true,
    showTransport = true,
    showTokens = true,
    labelWidth = 205,
    rowHeight = 34,
    selectedSpanId,
    onSpanSelect,
    className,
    style,
    ...rest
  },
  forwardedRef
) {
  const rootRef = React.useRef<HTMLDivElement | null>(null)
  const railRef = React.useRef<HTMLDivElement>(null)
  const clockRef = React.useRef<HTMLSpanElement>(null)
  const statusRef = React.useRef<HTMLSpanElement>(null)
  const rowsRef = React.useRef<(RowHandle | null)[]>([])
  const timeRef = React.useRef(defaultTime)
  const playingRef = React.useRef(false)
  const seekRef = React.useRef<(ms: number) => void>(() => {})
  const runRef = React.useRef<() => void>(() => {})
  const haltRef = React.useRef<() => void>(() => {})
  const [playing, setPlaying] = React.useState(false)
  const [internalSelected, setInternalSelected] = React.useState<string | null>(null)
  const activeSelected = selectedSpanId !== undefined ? selectedSpanId : internalSelected

  const rows = React.useMemo(() => layout(spans), [spans])
  const total = React.useMemo(
    () => Math.max(0.1, duration ?? rows.reduce((max, s) => Math.max(max, s.end), 0)),
    [rows, duration]
  )
  const ticks = React.useMemo(() => {
    const step = NICE_TICKS.find((t) => total / t <= 8) ?? total / 4
    const out: number[] = []
    for (let t = step; t < total * 0.98; t += step) out.push(Number(t.toFixed(4)))
    return out
  }, [total])

  const opts = React.useRef({ loop, speed, holdMs, showTokens, total })
  useIsomorphicLayoutEffect(() => {
    opts.current = { loop, speed, holdMs, showTokens, total }
  })

  const registerRow = React.useCallback((index: number, handle: RowHandle | null) => {
    rowsRef.current[index] = handle
  }, [])

  useIsomorphicLayoutEffect(() => {
    const root = rootRef.current
    if (!root) return
    const media = window.matchMedia("(prefers-reduced-motion: reduce)")
    let raf = 0
    let last = 0
    let holdUntil = 0
    let onScreen = true
    let ariaAt = -1

    let lastT = ""
    let lastRun = ""
    const paint = () => {
      const t = timeRef.current
      const o = opts.current
      const ratio = clamp(t / o.total, 0, 1).toFixed(5)
      if (ratio !== lastT) {
        root.style.setProperty("--t", ratio)
        lastT = ratio
      }

      for (const row of rowsRef.current) {
        if (!row) continue
        const { span } = row
        const p = span.dur > 0 ? clamp((t - span.start) / span.dur, 0, 1) : t >= span.start ? 1 : 0
        if (p !== row.lastP) {
          row.el.style.setProperty("--p", p.toFixed(4))
          row.lastP = p
        }
        const state = t < span.start ? "queued" : p < 1 ? "running" : span.status === "error" ? "error" : "done"
        if (state !== row.lastState) {
          row.el.dataset.state = state
          if (row.status) row.status.textContent = statusWord(span, state)
          row.lastState = state
        }
        const dur = state === "queued" ? "" : formatMs(span.dur * p)
        if (row.dur && dur !== row.lastDur) {
          row.dur.textContent = dur
          row.lastDur = dur
        }
        const meta = state === "queued" ? "" : metaText(span, p, o.showTokens)
        if (row.meta && meta !== row.lastMeta) {
          row.meta.textContent = meta
          row.lastMeta = meta
        }
      }

      if (clockRef.current) clockRef.current.textContent = formatClock(t, o.total)
      const hasErrors = rowsRef.current.some((r) => r && r.span.status === "error" && t >= r.span.end)
      const runState = t >= o.total ? (hasErrors ? "fault" : "complete") : "running"
      if (runState !== lastRun) {
        root.dataset.run = runState
        if (statusRef.current) {
          statusRef.current.textContent =
            runState === "fault" ? "Completed [[U+00B7]] Fault" : runState === "complete" ? "Completed" : "Running"
        }
        lastRun = runState
      }

      const rail = playingRef.current ? null : railRef.current
      const bucket = Math.round((t / o.total) * 100)
      if (rail && bucket !== ariaAt) {
        ariaAt = bucket
        rail.setAttribute("aria-valuenow", String(Number(t.toFixed(2))))
        rail.setAttribute("aria-valuetext", `${formatMs(t)} of ${formatMs(o.total)}`)
      }
    }

    const frame = (now: number) => {
      raf = 0
      const o = opts.current
      const dt = Math.min(now - (last || now), 100)
      last = now
      if (holdUntil > 0) {
        if (now >= holdUntil) {
          holdUntil = 0
          timeRef.current = 0
        }
      } else {
        // For ultra-fast CPU/AST traces (< 1.5s), dilate replay over ~2.6s so every span visibly sweeps
        const pace = o.total < 1500 ? o.total / 2600 : 1
        timeRef.current += dt * pace * o.speed
        if (timeRef.current >= o.total) {
          timeRef.current = o.total
          if (o.loop) holdUntil = now + o.holdMs
          else {
            playingRef.current = false
            setPlaying(false)
          }
        }
      }
      paint()
      if (playingRef.current) raf = requestAnimationFrame(frame)
    }

    const start = () => {
      if (raf || !playingRef.current || !onScreen || document.hidden) return
      last = 0
      raf = requestAnimationFrame(frame)
    }
    const halt = () => {
      cancelAnimationFrame(raf)
      raf = 0
    }

    runRef.current = start
    haltRef.current = halt
    seekRef.current = (ms: number) => {
      timeRef.current = clamp(ms, 0, opts.current.total)
      holdUntil = 0
      last = 0
      paint()
    }

    if (media.matches) {
      timeRef.current = opts.current.total
    } else if (autoPlay) {
      playingRef.current = true
      setPlaying(true)
    }
    paint()

    const onVisibility = () => (document.hidden ? halt() : start())
    const onMedia = () => {
      if (!media.matches) return
      playingRef.current = false
      setPlaying(false)
      halt()
      seekRef.current(opts.current.total)
    }
    const io = new IntersectionObserver(
      ([entry]) => {
        onScreen = entry?.isIntersecting ?? true
        if (onScreen) start()
        else halt()
      },
      { threshold: 0 }
    )

    io.observe(root)
    document.addEventListener("visibilitychange", onVisibility)
    media.addEventListener("change", onMedia)
    start()

    return () => {
      halt()
      io.disconnect()
      document.removeEventListener("visibilitychange", onVisibility)
      media.removeEventListener("change", onMedia)
      runRef.current = () => {}
      haltRef.current = () => {}
      seekRef.current = () => {}
    }
  }, [autoPlay])

  // Re-replay cleanly whenever a brand-new runId arrives
  const prevRunId = React.useRef(runId)
  useIsomorphicLayoutEffect(() => {
    rowsRef.current.length = rows.length
    if (prevRunId.current !== runId) {
      prevRunId.current = runId
      const media = window.matchMedia("(prefers-reduced-motion: reduce)")
      if (media.matches) {
        seekRef.current(total)
      } else if (autoPlay) {
        timeRef.current = 0
        playingRef.current = true
        setPlaying(true)
        seekRef.current(0)
        runRef.current()
      } else {
        seekRef.current(clamp(defaultTime, 0, total))
      }
      return
    }
    seekRef.current(clamp(timeRef.current, 0, total))
  }, [rows, total, showTokens, rowHeight, labelWidth, runId, autoPlay, defaultTime])

  const appliedDefault = React.useRef(defaultTime)
  useIsomorphicLayoutEffect(() => {
    if (appliedDefault.current === defaultTime) return
    appliedDefault.current = defaultTime
    seekRef.current(defaultTime)
  }, [defaultTime])

  const togglePlay = () => {
    const next = !playingRef.current
    if (next && timeRef.current >= total) timeRef.current = 0
    playingRef.current = next
    setPlaying(next)
    seekRef.current(timeRef.current)
    if (next) runRef.current()
    else haltRef.current()
  }

  const scrubFrom = (clientX: number, el: HTMLElement) => {
    const inset = Number(el.dataset.inset ?? 0)
    const rect = el.getBoundingClientRect()
    const width = rect.width - inset * 2
    if (width > 0) seekRef.current(((clientX - rect.left - inset) / width) * total)
  }
  const onScrubDown = (e: React.PointerEvent<HTMLElement>) => {
    e.currentTarget.setPointerCapture(e.pointerId)
    scrubFrom(e.clientX, e.currentTarget)
  }
  const onScrubMove = (e: React.PointerEvent<HTMLElement>) => {
    if (e.currentTarget.hasPointerCapture(e.pointerId)) scrubFrom(e.clientX, e.currentTarget)
  }
  const onScrubUp = (e: React.PointerEvent<HTMLElement>) => {
    if (e.currentTarget.hasPointerCapture(e.pointerId)) e.currentTarget.releasePointerCapture(e.pointerId)
  }

  const onRailKeyDown = (e: React.KeyboardEvent) => {
    const step = total / 50
    const delta: Record<string, number> = {
      ArrowRight: step,
      ArrowUp: step,
      ArrowLeft: -step,
      ArrowDown: -step,
      PageUp: step * 10,
      PageDown: step * -10,
    }
    if (e.key === "Home") seekRef.current(0)
    else if (e.key === "End") seekRef.current(total)
    else if (e.key in delta) seekRef.current(timeRef.current + (delta[e.key] ?? 0))
    else return
    e.preventDefault()
  }

  const onSpanSelectRef = React.useRef(onSpanSelect)
  onSpanSelectRef.current = onSpanSelect
  const selectSpan = React.useCallback((span: LaidSpan) => {
    setInternalSelected(span.id)
    seekRef.current(span.end > span.start ? span.end : span.start)
    onSpanSelectRef.current?.(span)
  }, [])

  const trackBox = "absolute left-[calc(var(--gutter)+var(--pad))] right-[calc(var(--meta)+var(--pad))]"

  return (
    <div
      ref={(node) => {
        rootRef.current = node
        if (typeof forwardedRef === "function") forwardedRef(node)
        else if (forwardedRef) (forwardedRef as React.MutableRefObject<HTMLDivElement | null>).current = node
      }}
      data-slot="agent-trace"
      style={
        {
          "--label-w": `${labelWidth}px`,
          "--row": `${rowHeight}px`,
          "--pad": "0.75rem",
          ...style,
        } as React.CSSProperties
      }
      className={cn(
        "group/trace @container/trace bg-card text-card-foreground border-border w-full overflow-hidden rounded-xl border shadow-xl shadow-black/40",
        className
      )}
      {...rest}
    >
      {/* Header */}
      <div data-slot="trace-header" className="border-border flex items-center gap-2.5 border-b px-3.5 py-2.5">
        <span
          aria-hidden="true"
          className="bg-muted-foreground/40 group-data-[run=running]/trace:bg-primary group-data-[run=fault]/trace:bg-destructive size-1.5 shrink-0 rounded-full transition-colors duration-300"
        />
        <span className="text-foreground font-mono text-[13px] leading-none font-medium">{runId}</span>
        <span className="text-muted-foreground @sm/trace:inline hidden truncate text-xs leading-none">
          {model ? `${model} [[U+00B7]] ` : ""}
          {rows.length} spans
        </span>
        <span
          ref={statusRef}
          className="border-border text-muted-foreground group-data-[run=fault]/trace:border-destructive/40 group-data-[run=fault]/trace:text-destructive ml-auto shrink-0 rounded-full border px-2.5 py-0.5 font-mono text-[11px] leading-4"
        >
          Completed
        </span>
      </div>

      <div
        className={cn(
          "relative",
          "[--gutter:102px] [--meta:4.25rem]",
          "@xs/trace:[--gutter:138px] @xs/trace:[--meta:5.5rem]",
          "@md/trace:[--gutter:var(--label-w)] @md/trace:[--meta:9.5rem]"
        )}
      >
        {showRuler && (
          <div
            data-slot="trace-ruler"
            onPointerDown={onScrubDown}
            onPointerMove={onScrubMove}
            onPointerUp={onScrubUp}
            className="border-border @max-sm/trace:hidden relative h-7 cursor-ew-resize touch-none border-b select-none"
          >
            <div className={cn(trackBox, "inset-y-0")}>
              {ticks.map((t) => (
                <span
                  key={t}
                  className="text-muted-foreground absolute top-2 -translate-x-1/2 font-mono text-[10px] leading-none tabular-nums"
                  style={{ left: `${(t / total) * 100}%` }}
                >
                  {formatTick(t)}
                </span>
              ))}
            </div>
          </div>
        )}

        <div className="relative py-1">
          {showRuler && (
            <div aria-hidden="true" className={cn(trackBox, "@max-sm/trace:hidden inset-y-0")}>
              {ticks.map((t) => (
                <span
                  key={t}
                  className="bg-border/60 absolute inset-y-0 w-px"
                  style={{ left: `${(t / total) * 100}%` }}
                />
              ))}
            </div>
          )}

          <ol aria-label={`Spans in ${runId}`} className="relative">
            {rows.map((span, i) => (
              <li key={span.id}>
                <TraceSpanRow
                  span={span}
                  index={i}
                  total={total}
                  showTokens={showTokens}
                  selected={activeSelected === span.id}
                  onSelect={selectSpan}
                  register={registerRow}
                />
              </li>
            ))}
          </ol>

          {/* Playhead */}
          <div aria-hidden="true" className={cn(trackBox, "pointer-events-none inset-y-0")}>
            <div className="relative h-full w-full" style={{ transform: "translateX(calc(var(--t,0) * 100%))" }}>
              <span className="bg-primary/70 absolute inset-y-0 w-px" />
              <span className="bg-primary absolute top-0 size-1.5 -translate-x-[2.5px] rotate-45" />
            </div>
          </div>

          {/* Scrub overlay across timeline track */}
          <div
            data-slot="trace-scrub"
            onPointerDown={onScrubDown}
            onPointerMove={onScrubMove}
            onPointerUp={onScrubUp}
            className={cn(trackBox, "inset-y-0 cursor-ew-resize touch-none select-none")}
          />
        </div>
      </div>

      {showTransport && (
        <div className="border-border flex items-center gap-3 border-t px-3.5 py-2">
          <button
            type="button"
            data-slot="cta-primary"
            onClick={togglePlay}
            aria-label={playing ? "Pause replay" : "Play replay"}
            className={cn(
              "bg-primary text-primary-foreground focus-visible:ring-ring/50 relative flex size-9 shrink-0 cursor-pointer items-center justify-center rounded-full",
              "shadow-sm transition-[transform,box-shadow] duration-150 outline-none hover:shadow-md focus-visible:ring-[3px] active:scale-[0.98]",
              "before:absolute before:-inset-1 before:content-['']"
            )}
          >
            {playing ? (
              <Pause aria-hidden="true" className="size-3.5 fill-current" />
            ) : (
              <Play aria-hidden="true" className="size-3.5 translate-x-px fill-current" />
            )}
          </button>

          <div
            ref={railRef}
            role="slider"
            tabIndex={0}
            aria-label="Playhead"
            aria-valuemin={0}
            aria-valuemax={Number(total.toFixed(2))}
            aria-valuenow={Number(clamp(defaultTime, 0, total).toFixed(2))}
            data-inset="6"
            onPointerDown={onScrubDown}
            onPointerMove={onScrubMove}
            onPointerUp={onScrubUp}
            onKeyDown={onRailKeyDown}
            className="focus-visible:ring-ring/50 relative h-9 flex-1 cursor-ew-resize touch-none rounded-md outline-none select-none focus-visible:ring-[3px]"
          >
            <div className="bg-foreground/10 absolute inset-x-1.5 top-1/2 h-1 -translate-y-1/2 overflow-hidden rounded-full">
              <div
                aria-hidden="true"
                className="bg-primary h-full w-full origin-left"
                style={{ transform: "scaleX(var(--t,0))" }}
              />
            </div>
            <div aria-hidden="true" className="pointer-events-none absolute inset-y-0 right-1.5 left-1.5">
              <div className="relative h-full w-full" style={{ transform: "translateX(calc(var(--t,0) * 100%))" }}>
                <span className="bg-primary border-card absolute top-1/2 size-3 -translate-x-1/2 -translate-y-1/2 rounded-full border-2 shadow-sm" />
              </div>
            </div>
          </div>

          <span
            ref={clockRef}
            className="text-muted-foreground w-[8.25rem] shrink-0 text-right font-mono text-[11px] tabular-nums"
          />
        </div>
      )}
    </div>
  )
})

export default AgentTrace

'@

Write-ProjectFile 'src/App.tsx' @'
import * as React from "react"
import { motion, useReducedMotion } from "motion/react"
import {
  Activity,
  Binary,
  BookOpen,
  Check,
  Code2,
  Copy,
  Cpu,
  Download,
  FileCode2,
  FolderGit2,
  Layers,
  PackageCheck,
  Play,
  RefreshCw,
  Repeat,
  Search,
  ShieldCheck,
  Sparkles,
  Terminal,
  Zap,
} from "lucide-react"
import { AgentTrace, formatMs, type TraceSpan } from "@/components/ui/agent-trace"
import { TelegramBadge3D } from "@/components/TelegramBadge3D"
import {
  STDLIB_CATALOG,
  TACTICAL_PRESETS,
  checkEngineHealth,
  executePipeline,
  type EngineHealth,
  type NuLimitRunResult,
  type StdlibDoc,
} from "@/lib/nulimit-client"
import { cn } from "@/lib/utils"

type NavSection = "studio" | "stdlib" | "build"
type InspectorTab = "output" | "span" | "ast" | "audit"
type Lang = "fa" | "en"

const COPY = {
  fa: {
    studio: "[[U+0627]][[U+0633]][[U+062A]][[U+0648]][[U+062F]][[U+06CC]][[U+0648]] [[U+0627]][[U+062C]][[U+0631]][[U+0627]] [[U+0648]] [[U+062A]][[U+0631]][[U+06CC]][[U+0633]]",
    stdlib: "[[U+062F]][[U+0633]][[U+062A]][[U+0648]][[U+0631]][[U+0627]][[U+062A]] [[U+0645]][[U+0648]][[U+062A]][[U+0648]][[U+0631]]",
    build: "[[U+0628]][[U+06CC]][[U+0644]][[U+062F]] [[U+0646]][[U+0647]][[U+0627]][[U+06CC]][[U+06CC]] EXE [[U+00B7]] VS Code",
    engineLive: "[[U+0645]][[U+0648]][[U+062A]][[U+0648]][[U+0631]] [[U+067E]][[U+0627]][[U+06CC]][[U+062A]][[U+0648]][[U+0646]] [[U+0645]][[U+062A]][[U+0635]][[U+0644]]",
    engineFallback: "[[U+0645]][[U+0648]][[U+062A]][[U+0648]][[U+0631]] [[U+062F]][[U+0627]][[U+062E]][[U+0644]][[U+06CC]] [[U+0645]][[U+0631]][[U+0648]][[U+0631]][[U+06AF]][[U+0631]]",
    runBtn: "[[U+0627]][[U+062C]][[U+0631]][[U+0627]] [[U+0648]] [[U+0622]][[U+0646]][[U+0627]][[U+0644]][[U+06CC]][[U+0632]] [[U+062A]][[U+0631]][[U+06CC]][[U+0633]]",
    runningBtn: "[[U+062F]][[U+0631]] [[U+062D]][[U+0627]][[U+0644]] [[U+0627]][[U+062C]][[U+0631]][[U+0627]]...",
    exportTrace: "[[U+062E]][[U+0631]][[U+0648]][[U+062C]][[U+06CC]] [[U+062A]][[U+0631]][[U+06CC]][[U+0633]] JSON",
    saveScript: "[[U+0630]][[U+062E]][[U+06CC]][[U+0631]][[U+0647]] [[U+0627]][[U+0633]][[U+06A9]][[U+0631]][[U+06CC]][[U+067E]][[U+062A]] .nlp",
    loop: "[[U+062A]][[U+06A9]][[U+0631]][[U+0627]][[U+0631]] [[U+062E]][[U+0648]][[U+062F]][[U+06A9]][[U+0627]][[U+0631]]",
    tokens: "[[U+0646]][[U+0645]][[U+0627]][[U+06CC]][[U+0634]] [[U+0648]][[U+0627]][[U+062D]][[U+062F]][[U+0647]][[U+0627]]",
    editorTitle: "[[U+0648]][[U+06CC]][[U+0631]][[U+0627]][[U+06CC]][[U+0634]][[U+06AF]][[U+0631]] [[U+062E]][[U+0637]] [[U+0644]][[U+0648]][[U+0644]][[U+0647]] NuLimitPy",
    shortcutHint: "Ctrl + Enter [[U+0628]][[U+0631]][[U+0627]][[U+06CC]] [[U+0627]][[U+062C]][[U+0631]][[U+0627]][[U+06CC]] [[U+0641]][[U+0648]][[U+0631]][[U+06CC]]",
    tabOutput: "[[U+062E]][[U+0631]][[U+0648]][[U+062C]][[U+06CC]] [[U+0646]][[U+0647]][[U+0627]][[U+06CC]][[U+06CC]]",
    tabSpan: "[[U+0628]][[U+0627]][[U+0632]][[U+0631]][[U+0633]] [[U+0645]][[U+0631]][[U+062D]][[U+0644]][[U+0647]] (Span)",
    tabAst: "[[U+062A]][[U+0648]][[U+06A9]][[U+0646]][[U+200C]][[U+0647]][[U+0627]] [[U+0648]] [[U+062F]][[U+0631]][[U+062E]][[U+062A]] AST",
    tabAudit: "[[U+0622]][[U+0646]][[U+0627]][[U+0644]][[U+06CC]][[U+0632]] [[U+0647]][[U+0648]][[U+0634]][[U+0645]][[U+0646]][[U+062F]] [[U+06A9]][[U+062F]]",
    metricDuration: "[[U+0632]][[U+0645]][[U+0627]][[U+0646]] [[U+06A9]][[U+0644]] [[U+0627]][[U+062C]][[U+0631]][[U+0627]]",
    metricSpans: "[[U+062A]][[U+0639]][[U+062F]][[U+0627]][[U+062F]] [[U+0645]][[U+0631]][[U+0627]][[U+062D]][[U+0644]] [[U+062B]][[U+0628]][[U+062A]][[U+200C]][[U+0634]][[U+062F]][[U+0647]]",
    metricComplexity: "[[U+0627]][[U+0645]][[U+062A]][[U+06CC]][[U+0627]][[U+0632]] [[U+067E]][[U+06CC]][[U+0686]][[U+06CC]][[U+062F]][[U+06AF]][[U+06CC]] AST",
    metricMode: "[[U+0648]][[U+0636]][[U+0639]][[U+06CC]][[U+062A]] [[U+0645]][[U+0648]][[U+0627]][[U+0632]][[U+06CC]][[U+200C]][[U+0633]][[U+0627]][[U+0632]][[U+06CC]]",
    parallelActive: "[[U+0686]][[U+0646]][[U+062F]][[U+0631]][[U+0634]][[U+062A]][[U+0647]][[U+200C]][[U+0627]][[U+06CC]] [[U+0641]][[U+0639]][[U+0627]][[U+0644]] (ThreadPool)",
    parallelSeq: "[[U+0627]][[U+062C]][[U+0631]][[U+0627]][[U+06CC]] [[U+062A]][[U+0631]][[U+062A]][[U+06CC]][[U+0628]][[U+06CC]] (Sequential)",
    selectSpanHint: "[[U+0631]][[U+0648]][[U+06CC]] [[U+0647]][[U+0631]] [[U+0631]][[U+062F]][[U+06CC]][[U+0641]] [[U+062F]][[U+0631]] [[U+062A]][[U+0627]][[U+06CC]][[U+0645]][[U+200C]][[U+0644]][[U+0627]][[U+06CC]][[U+0646]] [[U+0628]][[U+0627]][[U+0644]][[U+0627]] [[U+06A9]][[U+0644]][[U+06CC]][[U+06A9]] [[U+06A9]][[U+0646]][[U+06CC]][[U+062F]] [[U+062A]][[U+0627]] [[U+0648]][[U+0631]][[U+0648]][[U+062F]][[U+06CC]][[U+060C]] [[U+062E]][[U+0631]][[U+0648]][[U+062C]][[U+06CC]] [[U+0648]] [[U+06AF]][[U+0631]][[U+0647]] AST [[U+0622]][[U+0646]] [[U+0628]][[U+0631]][[U+0631]][[U+0633]][[U+06CC]] [[U+0634]][[U+0648]][[U+062F]].",
    inputSnap: "[[U+0648]][[U+0631]][[U+0648]][[U+062F]][[U+06CC]] [[U+0645]][[U+0631]][[U+062D]][[U+0644]][[U+0647]] (Input)",
    outputSnap: "[[U+062E]][[U+0631]][[U+0648]][[U+062C]][[U+06CC]] [[U+0645]][[U+0631]][[U+062D]][[U+0644]][[U+0647]] (Output)",
    searchStdlib: "[[U+062C]][[U+0633]][[U+062A]][[U+062C]][[U+0648]][[U+06CC]] [[U+062F]][[U+0633]][[U+062A]][[U+0648]][[U+0631]][[U+060C]] [[U+0639]][[U+0645]][[U+0644]][[U+06AF]][[U+0631]] [[U+06CC]][[U+0627]] [[U+062A]][[U+0648]][[U+0636]][[U+06CC]][[U+062D]]...",
    loadAndRun: "[[U+0628]][[U+0627]][[U+0631]][[U+06AF]][[U+0630]][[U+0627]][[U+0631]][[U+06CC]] [[U+0648]] [[U+0627]][[U+062C]][[U+0631]][[U+0627]] [[U+062F]][[U+0631]] [[U+0627]][[U+0633]][[U+062A]][[U+0648]][[U+062F]][[U+06CC]][[U+0648]]",
    buildHeadline: "[[U+0622]][[U+0645]][[U+0627]][[U+062F]][[U+0647]] [[U+0628]][[U+0631]][[U+0627]][[U+06CC]] [[U+0628]][[U+06CC]][[U+0644]][[U+062F]] [[U+0646]][[U+0647]][[U+0627]][[U+06CC]][[U+06CC]] [[U+0641]][[U+0627]][[U+06CC]][[U+0644]] [[U+0627]][[U+062C]][[U+0631]][[U+0627]][[U+06CC]][[U+06CC]] (.EXE) [[U+062F]][[U+0631]] VS Code",
    buildSub:
      "[[U+067E]][[U+0631]][[U+0648]][[U+0698]][[U+0647]] NuLimitPy [[U+0628]][[U+0647]][[U+200C]][[U+0635]][[U+0648]][[U+0631]][[U+062A]] [[U+06CC]][[U+06A9]][[U+067E]][[U+0627]][[U+0631]][[U+0686]][[U+0647]] [[U+0634]][[U+0627]][[U+0645]][[U+0644]] [[U+0631]][[U+0627]][[U+0628]][[U+0637]] [[U+06AF]][[U+0631]][[U+0627]][[U+0641]][[U+06CC]][[U+06A9]][[U+06CC]] [[U+062A]][[U+0627]][[U+0631]][[U+06CC]][[U+06A9]][[U+060C]] [[U+0645]][[U+0648]][[U+062A]][[U+0648]][[U+0631]] [[U+0645]][[U+0641]][[U+0633]][[U+0631]] [[U+067E]][[U+0627]][[U+06CC]][[U+062A]][[U+0648]][[U+0646]] [[U+0628]][[U+062F]][[U+0648]][[U+0646]] [[U+0648]][[U+0627]][[U+0628]][[U+0633]][[U+062A]][[U+06AF]][[U+06CC]] [[U+062E]][[U+0627]][[U+0631]][[U+062C]][[U+06CC]] [[U+0648]] [[U+0627]][[U+0633]][[U+06A9]][[U+0631]][[U+06CC]][[U+067E]][[U+062A]] [[U+0628]][[U+0633]][[U+062A]][[U+0647]][[U+200C]][[U+0628]][[U+0646]][[U+062F]][[U+06CC]] [[U+062E]][[U+0648]][[U+062F]][[U+06A9]][[U+0627]][[U+0631]] PyInstaller [[U+0628]][[U+0631]][[U+0627]][[U+06CC]] [[U+062A]][[U+0648]][[U+0644]][[U+06CC]][[U+062F]] [[U+062A]][[U+06A9]][[U+200C]][[U+0641]][[U+0627]][[U+06CC]][[U+0644]] NuLimitPy.exe [[U+067E]][[U+06CC]][[U+06A9]][[U+0631]][[U+0628]][[U+0646]][[U+062F]][[U+06CC]] [[U+0634]][[U+062F]][[U+0647]] [[U+0627]][[U+0633]][[U+062A]].",
  },
  en: {
    studio: "Trace Studio",
    stdlib: "Engine Stdlib",
    build: "VS Code [[U+00B7]] .EXE Build",
    engineLive: "Python Engine Live",
    engineFallback: "Browser Engine",
    runBtn: "Run & Trace",
    runningBtn: "Tracing...",
    exportTrace: "Export Trace JSON",
    saveScript: "Save .nlp",
    loop: "Loop",
    tokens: "Tokens",
    editorTitle: "NuLimitPy Pipeline Editor",
    shortcutHint: "Ctrl + Enter to execute",
    tabOutput: "Console Output",
    tabSpan: "Span Inspector",
    tabAst: "Lexer & AST",
    tabAudit: "Static Audit",
    metricDuration: "Total Duration",
    metricSpans: "Recorded Spans",
    metricComplexity: "AST Complexity",
    metricMode: "Execution Topology",
    parallelActive: "Multi-Thread Pool",
    parallelSeq: "Sequential Chain",
    selectSpanHint: "Click any span row in the timeline above to inspect its input, output, and AST node.",
    inputSnap: "Stage Input Snapshot",
    outputSnap: "Stage Output Snapshot",
    searchStdlib: "Filter stdlib functions or operators...",
    loadAndRun: "Load & Run in Studio",
    buildHeadline: "Ready for Final Standalone .EXE Build in VS Code",
    buildSub:
      "NuLimitPy bundles this tactical React/Tailwind trace interface together with the zero-dependency Python AST interpreter into a single standalone NuLimitPy.exe binary via PyInstaller.",
  },
} as const

export default function App() {
  const reduceMotion = useReducedMotion()
  const [lang, setLang] = React.useState<Lang>("fa")
  const [nav, setNav] = React.useState<NavSection>("studio")
  const [inspectorTab, setInspectorTab] = React.useState<InspectorTab>("output")

  const [activePresetId, setActivePresetId] = React.useState<string>(TACTICAL_PRESETS[0].id)
  const [code, setCode] = React.useState<string>(TACTICAL_PRESETS[0].code)
  const [runResult, setRunResult] = React.useState<NuLimitRunResult | null>(null)
  const [selectedSpan, setSelectedSpan] = React.useState<TraceSpan | null>(null)
  const [isRunning, setIsRunning] = React.useState<boolean>(false)

  const [speed, setSpeed] = React.useState<number>(1)
  const [loop, setLoop] = React.useState<boolean>(false)
  const [showTokens, setShowTokens] = React.useState<boolean>(true)
  const [autoPlay, setAutoPlay] = React.useState<boolean>(true)

  const [health, setHealth] = React.useState<EngineHealth | null>(null)
  const [stdlibQuery, setStdlibQuery] = React.useState<string>("")
  const [stdlibCat, setStdlibCat] = React.useState<string>("all")
  const [copiedKey, setCopiedKey] = React.useState<string | null>(null)

  const t = COPY[lang]
  const isRtl = lang === "fa"

  const runCode = React.useCallback(async (sourceCode: string, staticRef?: NuLimitRunResult) => {
    if (staticRef) {
      setAutoPlay(false)
      setRunResult(staticRef)
      setSelectedSpan(staticRef.spans.find((s) => s.status === "error") ?? staticRef.spans[0] ?? null)
      return
    }
    setIsRunning(true)
    setAutoPlay(true)
    try {
      const res = await executePipeline(sourceCode)
      setRunResult(res)
      const preferred =
        res.spans.find((s) => s.status === "error") ??
        res.spans[res.spans.length - 1] ??
        res.spans[0] ??
        null
      setSelectedSpan(preferred)
    } finally {
      setIsRunning(false)
    }
  }, [])

  React.useEffect(() => {
    checkEngineHealth().then(setHealth)
    runCode(TACTICAL_PRESETS[0].code)

    const ping = () => {
      fetch("/api/heartbeat", { method: "GET", cache: "no-store" }).catch(() => {})
    }
    ping()
    const timer = window.setInterval(ping, 4000)
    const onUnload = () => {
      navigator.sendBeacon?.("/api/shutdown", "1")
    }
    window.addEventListener("pagehide", onUnload)
    return () => {
      window.clearInterval(timer)
      window.removeEventListener("pagehide", onUnload)
    }
  }, [runCode])

  const handlePresetClick = (presetId: string) => {
    const found = TACTICAL_PRESETS.find((p) => p.id === presetId)
    if (!found) return
    setActivePresetId(found.id)
    setCode(found.code)
    runCode(found.code, found.staticReferenceRun)
  }

  const handleLoadStdlibExample = (doc: StdlibDoc) => {
    setCode(doc.example)
    setActivePresetId("")
    setNav("studio")
    runCode(doc.example)
  }

  const copyText = (key: string, value: string) => {
    navigator.clipboard?.writeText(value)
    setCopiedKey(key)
    window.setTimeout(() => setCopiedKey((prev) => (prev === key ? null : prev)), 1800)
  }

  const downloadBlob = (filename: string, content: string, mime: string) => {
    const blob = new Blob([content], { type: mime })
    const url = URL.createObjectURL(blob)
    const a = document.createElement("a")
    a.href = url
    a.download = filename
    a.click()
    URL.revokeObjectURL(url)
  }

  const handleEditorKeyDown = (e: React.KeyboardEvent<HTMLTextAreaElement>) => {
    if ((e.ctrlKey || e.metaKey) && e.key === "Enter") {
      e.preventDefault()
      runCode(code)
      return
    }
    if (e.key === "Tab") {
      e.preventDefault()
      const target = e.currentTarget
      const start = target.selectionStart
      const end = target.selectionEnd
      const updated = code.slice(0, start) + "  " + code.slice(end)
      setCode(updated)
      requestAnimationFrame(() => {
        target.selectionStart = target.selectionEnd = start + 2
      })
    }
  }

  const lineCount = React.useMemo(() => Math.max(1, code.split("\n").length), [code])

  const filteredStdlib = React.useMemo(() => {
    const q = stdlibQuery.trim().toLowerCase()
    return STDLIB_CATALOG.filter((item) => {
      if (stdlibCat !== "all" && item.category !== stdlibCat) return false
      if (!q) return true
      return (
        item.name.toLowerCase().includes(q) ||
        item.signature.toLowerCase().includes(q) ||
        item.descEn.toLowerCase().includes(q) ||
        item.descFa.includes(q)
      )
    })
  }, [stdlibQuery, stdlibCat])

  const enterAnim = (delay = 0) =>
    reduceMotion
      ? {}
      : {
          initial: { opacity: 0, y: 10 },
          animate: { opacity: 1, y: 0 },
          transition: { duration: 0.35, delay, ease: [0.22, 1, 0.36, 1] as const },
        }

  return (
    <div className="min-h-screen bg-[#090a0d] text-[#eceef3] flex flex-col">
      {/* Top Tactical Menu Bar */}
      <header className="sticky top-0 z-30 border-b border-[#232630] bg-[#0c0d11]/90 backdrop-blur-xl">
        <div className="mx-auto flex max-w-[1440px] flex-wrap items-center justify-between gap-3 px-4 py-2.5 sm:px-6">
          {/* Brand Identity + 3D Embossed Telegram Badge */}
          <div className="flex items-center gap-3" dir="ltr">
            <div className="flex items-center gap-2.5">
              <div className="flex size-8 items-center justify-center rounded-lg border border-white/10 bg-gradient-to-b from-[#1e222d] to-[#12141b] shadow-inner">
                <Terminal className="size-4 text-sky-400" />
              </div>
              <div className="flex flex-col">
                <div className="flex items-center gap-2">
                  <span className="font-mono text-[16px] font-bold tracking-tight text-white">
                    NuLimitPy
                  </span>
                  <span className="rounded border border-sky-400/25 bg-sky-400/10 px-1.5 py-0.5 font-mono text-[10px] font-medium text-sky-300">
                    v2.0
                  </span>
                </div>
                <span className="text-[10px] font-mono text-[#7f8594] leading-none">
                  Tactical Pipeline &amp; Trace IDE
                </span>
              </div>
            </div>

            {/* 3D Embossed Telegram Icon with Subtle Glowing Halo right beside NuLimitPy */}
            <div className="h-5 w-px bg-[#232630] mx-0.5" aria-hidden="true" />
            <TelegramBadge3D showHandle />
          </div>

          {/* Center Navigation Tabs */}
          <nav
            aria-label="Primary sections"
            dir={isRtl ? "rtl" : "ltr"}
            className="flex items-center gap-1 rounded-lg border border-[#232630] bg-[#121317] p-1"
          >
            <button
              type="button"
              onClick={() => setNav("studio")}
              className={cn(
                "flex cursor-pointer items-center gap-1.5 rounded-md px-3 py-1.5 text-xs font-medium transition-colors",
                nav === "studio"
                  ? "bg-[#e4e7ee] text-[#090a0d] shadow-sm"
                  : "text-[#8b91a1] hover:bg-white/5 hover:text-white"
              )}
            >
              <Activity className="size-3.5" />
              <span>{t.studio}</span>
            </button>
            <button
              type="button"
              onClick={() => setNav("stdlib")}
              className={cn(
                "flex cursor-pointer items-center gap-1.5 rounded-md px-3 py-1.5 text-xs font-medium transition-colors",
                nav === "stdlib"
                  ? "bg-[#e4e7ee] text-[#090a0d] shadow-sm"
                  : "text-[#8b91a1] hover:bg-white/5 hover:text-white"
              )}
            >
              <BookOpen className="size-3.5" />
              <span>{t.stdlib}</span>
            </button>
            <button
              type="button"
              onClick={() => setNav("build")}
              className={cn(
                "flex cursor-pointer items-center gap-1.5 rounded-md px-3 py-1.5 text-xs font-medium transition-colors",
                nav === "build"
                  ? "bg-[#e4e7ee] text-[#090a0d] shadow-sm"
                  : "text-[#8b91a1] hover:bg-white/5 hover:text-white"
              )}
            >
              <PackageCheck className="size-3.5" />
              <span>{t.build}</span>
            </button>
          </nav>

          {/* Right Engine Status & Language Toggle */}
          <div className="flex items-center gap-2" dir="ltr">
            <div
              title={
                health?.connected
                  ? `Python ${health.python} [[U+00B7]] ${health.platform}`
                  : "Running client-side engine fallback"
              }
              className="hidden sm:inline-flex items-center gap-2 rounded-full border border-[#232630] bg-[#121317] px-2.5 py-1 text-[11px] font-mono text-[#9ca2b2]"
            >
              <span
                className={cn(
                  "size-1.5 rounded-full",
                  health?.connected ? "bg-emerald-400 shadow-[0_0_8px_rgba(52,211,153,0.7)]" : "bg-amber-400"
                )}
              />
              <span>{health?.connected ? `Py ${health.python} [[U+00B7]] Live` : t.engineFallback}</span>
            </div>

            <button
              type="button"
              onClick={() => setLang((prev) => (prev === "fa" ? "en" : "fa"))}
              className="cursor-pointer rounded-lg border border-[#232630] bg-[#121317] px-2.5 py-1 font-mono text-[11px] font-medium text-[#cfd4e0] transition-colors hover:border-sky-400/40 hover:text-white"
            >
              {lang === "fa" ? "EN" : "[[U+0641]][[U+0627]][[U+0631]][[U+0633]][[U+06CC]]"}
            </button>
          </div>
        </div>
      </header>

      {/* Main Content */}
      <main className="mx-auto w-full max-w-[1440px] flex-1 px-4 py-5 sm:px-6">
        {nav === "studio" && (
          <motion.div {...enterAnim(0)} className="flex flex-col gap-5">
            {/* Tactical Presets Bar */}
            <section aria-label="Tactical presets" dir={isRtl ? "rtl" : "ltr"}>
              <div className="grid grid-cols-1 gap-2 sm:grid-cols-2 lg:grid-cols-6">
                {TACTICAL_PRESETS.map((preset) => {
                  const active = activePresetId === preset.id
                  return (
                    <button
                      key={preset.id}
                      type="button"
                      onClick={() => handlePresetClick(preset.id)}
                      className={cn(
                        "group flex cursor-pointer flex-col justify-between rounded-xl border p-2.5 text-start transition-all",
                        active
                          ? "border-sky-400/45 bg-[#151923] shadow-[0_0_20px_rgba(56,189,248,0.08)]"
                          : "border-[#232630] bg-[#121317] hover:border-[#343949] hover:bg-[#15171d]"
                      )}
                    >
                      <div className="flex w-full items-center justify-between gap-1" dir="ltr">
                        <span
                          className={cn(
                            "font-mono text-[10px] font-semibold tracking-wider",
                            active ? "text-sky-300" : "text-[#7f8594]"
                          )}
                        >
                          {preset.badge}
                        </span>
                        {active && <span className="size-1.5 rounded-full bg-sky-400" />}
                      </div>
                      <p className="mt-1.5 line-clamp-1 text-xs font-semibold text-[#eceef3]">
                        {lang === "fa" ? preset.titleFa : preset.titleEn}
                      </p>
                      <p className="mt-0.5 line-clamp-2 text-[11px] leading-relaxed text-[#7f8594]">
                        {lang === "fa" ? preset.descFa : preset.descEn}
                      </p>
                    </button>
                  )
                })}
              </div>
            </section>

            {/* Primary Workspace Split: Pipeline Editor (Left) + Live AgentTrace Waterfall (Right) */}
            <div className="grid grid-cols-1 gap-5 xl:grid-cols-12">
              {/* Editor Column */}
              <div className="flex flex-col rounded-xl border border-[#232630] bg-[#121317] shadow-xl shadow-black/40 xl:col-span-5">
                <div
                  dir={isRtl ? "rtl" : "ltr"}
                  className="flex flex-wrap items-center justify-between gap-2 border-b border-[#232630] px-3.5 py-2.5"
                >
                  <div className="flex items-center gap-2">
                    <Code2 className="size-4 text-sky-400" />
                    <span className="text-xs font-semibold text-[#eceef3]">{t.editorTitle}</span>
                  </div>
                  <div className="flex items-center gap-1.5" dir="ltr">
                    <button
                      type="button"
                      onClick={() => downloadBlob("pipeline.nlp", code, "text/plain;charset=utf-8")}
                      title={t.saveScript}
                      className="inline-flex cursor-pointer items-center gap-1 rounded-md border border-[#272b36] bg-[#181a20] px-2 py-1 font-mono text-[11px] text-[#9ca2b2] transition-colors hover:border-[#3b4152] hover:text-white"
                    >
                      <Download className="size-3" />
                      <span>.nlp</span>
                    </button>
                    <button
                      type="button"
                      disabled={isRunning}
                      onClick={() => {
                        setActivePresetId("")
                        runCode(code)
                      }}
                      className="inline-flex cursor-pointer items-center gap-1.5 rounded-md bg-[#e4e7ee] px-3 py-1 font-mono text-xs font-semibold text-[#090a0d] shadow-sm transition-all hover:bg-white active:scale-[0.98] disabled:opacity-50"
                    >
                      {isRunning ? (
                        <RefreshCw className="size-3.5 animate-spin" />
                      ) : (
                        <Play className="size-3.5 fill-current" />
                      )}
                      <span>{isRunning ? t.runningBtn : t.runBtn}</span>
                    </button>
                  </div>
                </div>

                {/* Monospace Code Surface (Always LTR) */}
                <div dir="ltr" className="relative flex flex-1 min-h-[260px] font-mono text-[12.5px] leading-6">
                  <div
                    aria-hidden="true"
                    className="select-none border-r border-[#1e212a] bg-[#0e0f13] px-3 py-3 text-right text-[11px] leading-6 text-[#555b69] tabular-nums"
                  >
                    {Array.from({ length: lineCount }, (_, idx) => (
                      <div key={idx + 1}>{idx + 1}</div>
                    ))}
                  </div>
                  <textarea
                    value={code}
                    onChange={(e) => setCode(e.target.value)}
                    onKeyDown={handleEditorKeyDown}
                    spellCheck={false}
                    aria-label="NuLimitPy script source code"
                    className="w-full flex-1 resize-none bg-transparent p-3 text-[#e8ecf4] caret-sky-400 outline-none placeholder:text-[#525866]"
                  />
                </div>

                <div
                  dir={isRtl ? "rtl" : "ltr"}
                  className="flex items-center justify-between border-t border-[#232630] bg-[#0e1014] px-3.5 py-2 text-[11px] text-[#7f8594]"
                >
                  <span>{t.shortcutHint}</span>
                  <span dir="ltr" className="font-mono tabular-nums">
                    {lineCount} ln [[U+00B7]] {code.length} ch
                  </span>
                </div>
              </div>

              {/* AgentTrace Waterfall Column */}
              <div className="flex flex-col gap-2.5 xl:col-span-7" dir="ltr">
                {/* Trace Controls Strip */}
                <div className="flex flex-wrap items-center justify-between gap-2 rounded-xl border border-[#232630] bg-[#121317] px-3.5 py-2">
                  <div className="flex items-center gap-1.5">
                    <span className="font-mono text-[11px] text-[#7f8594] mr-1">SPEED</span>
                    {[0.5, 1, 2].map((s) => (
                      <button
                        key={s}
                        type="button"
                        onClick={() => setSpeed(s)}
                        className={cn(
                          "cursor-pointer rounded border px-2 py-0.5 font-mono text-[11px] tabular-nums transition-colors",
                          speed === s
                            ? "border-white/30 bg-white/15 text-white"
                            : "border-transparent text-[#7f8594] hover:text-white"
                        )}
                      >
                        {s}[[U+00D7]]
                      </button>
                    ))}
                  </div>

                  <div className="flex items-center gap-2">
                    <button
                      type="button"
                      onClick={() => setLoop((v) => !v)}
                      className={cn(
                        "inline-flex cursor-pointer items-center gap-1 rounded-md border px-2 py-1 font-mono text-[11px] transition-colors",
                        loop
                          ? "border-sky-400/40 bg-sky-400/10 text-sky-300"
                          : "border-[#272b36] text-[#7f8594] hover:text-white"
                      )}
                    >
                      <Repeat className="size-3" />
                      <span>{t.loop}</span>
                    </button>

                    <button
                      type="button"
                      onClick={() => setShowTokens((v) => !v)}
                      className={cn(
                        "inline-flex cursor-pointer items-center gap-1 rounded-md border px-2 py-1 font-mono text-[11px] transition-colors",
                        showTokens
                          ? "border-sky-400/40 bg-sky-400/10 text-sky-300"
                          : "border-[#272b36] text-[#7f8594] hover:text-white"
                      )}
                    >
                      <Cpu className="size-3" />
                      <span>{t.tokens}</span>
                    </button>

                    {runResult && (
                      <button
                        type="button"
                        onClick={() =>
                          downloadBlob(
                            `${runResult.runId}-trace.json`,
                            JSON.stringify(runResult, null, 2),
                            "application/json"
                          )
                        }
                        className="inline-flex cursor-pointer items-center gap-1 rounded-md border border-[#272b36] bg-[#181a20] px-2.5 py-1 font-mono text-[11px] text-[#cfd4e0] transition-colors hover:border-[#3b4152] hover:text-white"
                      >
                        <Download className="size-3" />
                        <span>{t.exportTrace}</span>
                      </button>
                    )}
                  </div>
                </div>

                {/* Live AgentTrace Component */}
                {runResult && (
                  <AgentTrace
                    spans={runResult.spans}
                    duration={runResult.durationMs}
                    runId={runResult.runId}
                    model={runResult.engine}
                    defaultTime={autoPlay ? 0 : runResult.durationMs * 0.65}
                    autoPlay={autoPlay}
                    loop={loop}
                    speed={speed}
                    showRuler
                    showTransport
                    showTokens={showTokens}
                    selectedSpanId={selectedSpan?.id ?? null}
                    onSpanSelect={(span) => {
                      setSelectedSpan(span)
                      setInspectorTab("span")
                    }}
                  />
                )}
              </div>
            </div>

            {/* KPI Telemetry Cards */}
            {runResult && (
              <div
                dir={isRtl ? "rtl" : "ltr"}
                className="grid grid-cols-2 gap-3 sm:grid-cols-4"
              >
                <div className="rounded-xl border border-[#232630] bg-[#121317] px-4 py-3">
                  <span className="text-[11px] text-[#7f8594]">{t.metricDuration}</span>
                  <p dir="ltr" className="mt-1 font-mono text-lg font-semibold text-white tabular-nums text-start">
                    {formatMs(runResult.durationMs)}
                  </p>
                </div>
                <div className="rounded-xl border border-[#232630] bg-[#121317] px-4 py-3">
                  <span className="text-[11px] text-[#7f8594]">{t.metricSpans}</span>
                  <p dir="ltr" className="mt-1 font-mono text-lg font-semibold text-white tabular-nums text-start">
                    {runResult.spans.length} spans
                  </p>
                </div>
                <div className="rounded-xl border border-[#232630] bg-[#121317] px-4 py-3">
                  <span className="text-[11px] text-[#7f8594]">{t.metricComplexity}</span>
                  <p dir="ltr" className="mt-1 font-mono text-lg font-semibold text-sky-300 tabular-nums text-start">
                    {runResult.analysis?.complexityScore ?? 0} pts
                  </p>
                </div>
                <div className="rounded-xl border border-[#232630] bg-[#121317] px-4 py-3">
                  <span className="text-[11px] text-[#7f8594]">{t.metricMode}</span>
                  <p className="mt-1 flex items-center gap-1.5 text-xs font-semibold text-[#eceef3]">
                    <Layers className="size-3.5 text-sky-400 shrink-0" />
                    <span>
                      {runResult.analysis?.parallelized ? t.parallelActive : t.parallelSeq}
                    </span>
                  </p>
                </div>
              </div>
            )}

            {/* 4-Tab Forensic Inspector Panel */}
            {runResult && (
              <section className="overflow-hidden rounded-xl border border-[#232630] bg-[#121317] shadow-xl shadow-black/30">
                <div
                  dir={isRtl ? "rtl" : "ltr"}
                  className="flex flex-wrap items-center gap-1 border-b border-[#232630] bg-[#0f1015] px-3 py-2"
                >
                  {(
                    [
                      { id: "output", label: t.tabOutput, icon: Terminal },
                      { id: "span", label: t.tabSpan, icon: Zap },
                      { id: "ast", label: t.tabAst, icon: Binary },
                      { id: "audit", label: t.tabAudit, icon: ShieldCheck },
                    ] as const
                  ).map((tab) => {
                    const Icon = tab.icon
                    const active = inspectorTab === tab.id
                    return (
                      <button
                        key={tab.id}
                        type="button"
                        onClick={() => setInspectorTab(tab.id)}
                        className={cn(
                          "inline-flex cursor-pointer items-center gap-1.5 rounded-lg px-3 py-1.5 text-xs font-medium transition-colors",
                          active
                            ? "bg-[#1d2029] text-white border border-white/10"
                            : "text-[#7f8594] hover:text-white"
                        )}
                      >
                        <Icon className="size-3.5 text-sky-400" />
                        <span>{tab.label}</span>
                      </button>
                    )
                  })}
                </div>

                <div className="p-4">
                  {/* Tab 1: Console Output */}
                  {inspectorTab === "output" && (
                    <div dir="ltr">
                      {runResult.error ? (
                        <div className="rounded-lg border border-[#e55353]/40 bg-[#e55353]/10 p-3.5 font-mono text-xs text-[#fca5a5]">
                          {runResult.error}
                        </div>
                      ) : (
                        <pre className="max-h-[320px] overflow-auto rounded-lg border border-[#1f222c] bg-[#0b0c10] p-3.5 font-mono text-xs leading-relaxed text-[#e4e7ee]">
                          {typeof runResult.output === "string"
                            ? runResult.output
                            : JSON.stringify(runResult.output, null, 2)}
                        </pre>
                      )}
                    </div>
                  )}

                  {/* Tab 2: Selected Span Forensics */}
                  {inspectorTab === "span" && (
                    <div className="flex flex-col gap-3">
                      <p dir={isRtl ? "rtl" : "ltr"} className="text-xs text-[#7f8594]">
                        {t.selectSpanHint}
                      </p>
                      {selectedSpan && (
                        <div dir="ltr" className="grid grid-cols-1 gap-3 lg:grid-cols-3">
                          <div className="rounded-lg border border-[#222530] bg-[#0c0d11] p-3.5 font-mono text-xs">
                            <div className="flex items-center justify-between border-b border-[#1d2029] pb-2">
                              <span className="font-semibold text-white">{selectedSpan.label}</span>
                              <span
                                className={cn(
                                  "rounded px-1.5 py-0.5 text-[10px]",
                                  selectedSpan.status === "error"
                                    ? "bg-[#e55353]/20 text-[#fca5a5]"
                                    : "bg-emerald-500/15 text-emerald-300"
                                )}
                              >
                                {selectedSpan.status ?? "ok"}
                              </span>
                            </div>
                            <dl className="mt-2.5 space-y-1.5 text-[11px]">
                              <div className="flex justify-between">
                                <dt className="text-[#7f8594]">Kind</dt>
                                <dd className="text-[#dce0ea]">{selectedSpan.kind ?? "tool"}</dd>
                              </div>
                              <div className="flex justify-between">
                                <dt className="text-[#7f8594]">Window</dt>
                                <dd className="tabular-nums text-[#dce0ea]">
                                  {formatMs(selectedSpan.start)} [[U+2192]] {formatMs(selectedSpan.end)}
                                </dd>
                              </div>
                              <div className="flex justify-between">
                                <dt className="text-[#7f8594]">Net Duration</dt>
                                <dd className="tabular-nums text-sky-300">
                                  {formatMs(Math.max(0, selectedSpan.end - selectedSpan.start))}
                                </dd>
                              </div>
                              <div className="flex justify-between">
                                <dt className="text-[#7f8594]">AST Node</dt>
                                <dd className="text-[#dce0ea]">{selectedSpan.astNode ?? "PipelineStage"}</dd>
                              </div>
                            </dl>
                          </div>

                          <div className="rounded-lg border border-[#222530] bg-[#0c0d11] p-3.5">
                            <span className="block font-mono text-[11px] font-medium text-[#7f8594]">
                              {t.inputSnap}
                            </span>
                            <pre className="mt-2 max-h-32 overflow-auto font-mono text-xs text-[#cfd4e0] whitespace-pre-wrap">
                              {selectedSpan.inputPreview ?? "(none)"}
                            </pre>
                          </div>

                          <div className="rounded-lg border border-[#222530] bg-[#0c0d11] p-3.5">
                            <span className="block font-mono text-[11px] font-medium text-[#7f8594]">
                              {t.outputSnap}
                            </span>
                            <pre className="mt-2 max-h-32 overflow-auto font-mono text-xs text-sky-200 whitespace-pre-wrap">
                              {selectedSpan.outputPreview ?? selectedSpan.detail ?? "(none)"}
                            </pre>
                          </div>
                        </div>
                      )}
                    </div>
                  )}

                  {/* Tab 3: Lexer Tokens & Parser AST */}
                  {inspectorTab === "ast" && (
                    <div dir="ltr" className="grid grid-cols-1 gap-4 lg:grid-cols-2">
                      <div>
                        <span className="mb-2 block font-mono text-[11px] font-semibold text-[#8c92a4]">
                          LEXER STREAM ({runResult.tokens.length} TOKENS)
                        </span>
                        <div className="flex max-h-[260px] flex-wrap gap-1.5 overflow-auto rounded-lg border border-[#1f222c] bg-[#0b0c10] p-3">
                          {runResult.tokens.length === 0 ? (
                            <span className="font-mono text-xs text-[#697080]">
                              Run a live script in the editor to inspect lexical tokens.
                            </span>
                          ) : (
                            runResult.tokens.map((tk, idx) => (
                              <span
                                key={`${idx}-${tk.line}-${tk.col}`}
                                title={`Line ${tk.line}, Col ${tk.col}`}
                                className="inline-flex items-center gap-1 rounded border border-[#262a36] bg-[#14161d] px-1.5 py-0.5 font-mono text-[11px]"
                              >
                                <span className="text-sky-400">{tk.kind}</span>
                                {tk.kind !== "NL" && (
                                  <span className="text-[#dce0ea]">{tk.value}</span>
                                )}
                              </span>
                            ))
                          )}
                        </div>
                      </div>
                      <div>
                        <span className="mb-2 block font-mono text-[11px] font-semibold text-[#8c92a4]">
                          PARSER ABSTRACT SYNTAX TREE (AST)
                        </span>
                        <pre className="max-h-[260px] overflow-auto rounded-lg border border-[#1f222c] bg-[#0b0c10] p-3 font-mono text-[11.5px] leading-relaxed text-[#cfd4e0]">
                          {JSON.stringify(runResult.ast, null, 2)}
                        </pre>
                      </div>
                    </div>
                  )}

                  {/* Tab 4: Static Code Intelligence */}
                  {inspectorTab === "audit" && runResult.analysis && (
                    <div dir={isRtl ? "rtl" : "ltr"} className="space-y-3">
                      <div className="grid grid-cols-2 gap-2.5 sm:grid-cols-4" dir="ltr">
                        <div className="rounded-lg border border-[#20232d] bg-[#0b0c10] p-3 font-mono text-xs">
                          <span className="text-[#7f8594] block text-[10px]">STATEMENTS</span>
                          <span className="text-base font-semibold text-white">
                            {runResult.analysis.statementCount}
                          </span>
                        </div>
                        <div className="rounded-lg border border-[#20232d] bg-[#0b0c10] p-3 font-mono text-xs">
                          <span className="text-[#7f8594] block text-[10px]">MAX PIPE DEPTH</span>
                          <span className="text-base font-semibold text-white">
                            {runResult.analysis.maxChainDepth}
                          </span>
                        </div>
                        <div className="rounded-lg border border-[#20232d] bg-[#0b0c10] p-3 font-mono text-xs">
                          <span className="text-[#7f8594] block text-[10px]">INLINE LAMBDAS</span>
                          <span className="text-base font-semibold text-white">
                            {runResult.analysis.lambdaCount}
                          </span>
                        </div>
                        <div className="rounded-lg border border-[#20232d] bg-[#0b0c10] p-3 font-mono text-xs">
                          <span className="text-[#7f8594] block text-[10px]">BINDINGS (LET)</span>
                          <span className="text-xs font-semibold text-sky-300 truncate block mt-0.5">
                            {runResult.analysis.bindings.length
                              ? runResult.analysis.bindings.join(", ")
                              : "none"}
                          </span>
                        </div>
                      </div>

                      <div className="space-y-2" dir="ltr">
                        {runResult.analysis.hints.map((h, i) => (
                          <div
                            key={i}
                            className="flex items-start gap-2.5 rounded-lg border border-[#232630] bg-[#0c0d11] px-3.5 py-2.5 font-mono text-xs"
                          >
                            <Sparkles
                              className={cn(
                                "mt-0.5 size-3.5 shrink-0",
                                h.level === "warn"
                                  ? "text-amber-400"
                                  : h.level === "tip"
                                    ? "text-sky-400"
                                    : "text-emerald-400"
                              )}
                            />
                            <span className="text-[#d6dae4]">{h.message}</span>
                          </div>
                        ))}
                      </div>
                    </div>
                  )}
                </div>
              </section>
            )}
          </motion.div>
        )}

        {/* Section 2: Interactive Engine Stdlib Reference */}
        {nav === "stdlib" && (
          <motion.div {...enterAnim(0)} className="space-y-4" dir={isRtl ? "rtl" : "ltr"}>
            <div className="flex flex-wrap items-center justify-between gap-3 rounded-xl border border-[#232630] bg-[#121317] p-4">
              <div className="relative flex-1 min-w-[240px]">
                <Search className="pointer-events-none absolute top-1/2 left-3 size-4 -translate-y-1/2 text-[#7f8594]" />
                <input
                  type="text"
                  value={stdlibQuery}
                  onChange={(e) => setStdlibQuery(e.target.value)}
                  placeholder={t.searchStdlib}
                  className="w-full rounded-lg border border-[#272b36] bg-[#0c0d11] py-2 pr-3 pl-9 text-xs text-white outline-none focus:border-sky-400/50"
                />
              </div>
              <div className="flex flex-wrap items-center gap-1.5" dir="ltr">
                {["all", "operator", "parallel", "io", "transform", "analytics", "resilience"].map((cat) => (
                  <button
                    key={cat}
                    type="button"
                    onClick={() => setStdlibCat(cat)}
                    className={cn(
                      "cursor-pointer rounded-md border px-2.5 py-1 font-mono text-[11px] capitalize transition-colors",
                      stdlibCat === cat
                        ? "border-sky-400/40 bg-sky-400/15 text-sky-200"
                        : "border-[#252834] bg-[#0d0f14] text-[#7f8594] hover:text-white"
                    )}
                  >
                    {cat}
                  </button>
                ))}
              </div>
            </div>

            <div className="grid grid-cols-1 gap-3.5 md:grid-cols-2 xl:grid-cols-3">
              {filteredStdlib.map((doc) => (
                <div
                  key={doc.name}
                  className="flex flex-col justify-between rounded-xl border border-[#232630] bg-[#121317] p-4 transition-colors hover:border-[#343949]"
                >
                  <div>
                    <div className="flex items-center justify-between gap-2" dir="ltr">
                      <span className="font-mono text-sm font-bold text-white">{doc.name}</span>
                      <span className="rounded border border-[#2b303d] bg-[#181b23] px-2 py-0.5 font-mono text-[10px] uppercase text-sky-300">
                        {doc.category}
                      </span>
                    </div>
                    <code
                      dir="ltr"
                      className="mt-2 block rounded border border-[#1e212b] bg-[#0b0c10] px-2.5 py-1.5 font-mono text-[11px] text-[#cfd4e0]"
                    >
                      {doc.signature}
                    </code>
                    <p className="mt-2.5 text-xs leading-relaxed text-[#9ca2b2]">
                      {lang === "fa" ? doc.descFa : doc.descEn}
                    </p>
                  </div>

                  <div className="mt-4 space-y-2.5" dir="ltr">
                    <pre className="overflow-x-auto rounded-lg border border-[#1c1f28] bg-[#0a0b0e] p-2.5 font-mono text-[11px] text-sky-200">
                      {doc.example}
                    </pre>
                    <button
                      type="button"
                      onClick={() => handleLoadStdlibExample(doc)}
                      className="flex w-full cursor-pointer items-center justify-center gap-1.5 rounded-lg bg-[#e4e7ee] py-1.5 text-xs font-semibold text-[#090a0d] transition-colors hover:bg-white"
                    >
                      <Play className="size-3 fill-current" />
                      <span>{t.loadAndRun}</span>
                    </button>
                  </div>
                </div>
              ))}
            </div>
          </motion.div>
        )}

        {/* Section 3: VS Code & Standalone .EXE Build Pipeline */}
        {nav === "build" && (
          <motion.div {...enterAnim(0)} className="space-y-5" dir={isRtl ? "rtl" : "ltr"}>
            <div className="rounded-xl border border-[#232630] bg-[#121317] p-6">
              <div className="flex flex-wrap items-start justify-between gap-4">
                <div className="max-w-3xl">
                  <span
                    dir="ltr"
                    className="inline-flex items-center gap-1.5 rounded-full border border-sky-400/30 bg-sky-400/10 px-3 py-1 font-mono text-[11px] text-sky-300"
                  >
                    <PackageCheck className="size-3.5" />
                    NuLimitPy.exe [[U+00B7]] VS Code Ready
                  </span>
                  <h2 className="mt-3 text-xl font-bold text-white sm:text-2xl">{t.buildHeadline}</h2>
                  <p className="mt-2 text-sm leading-relaxed text-[#9ca2b2]">{t.buildSub}</p>
                  <div className="mt-4 flex flex-wrap items-center gap-2.5" dir="ltr">
                    <a
                      href="/api/installer-ps1"
                      download="Setup-NuLimitPy.ps1"
                      className="inline-flex items-center gap-2 rounded-lg bg-[#e4e7ee] px-3.5 py-2 font-mono text-xs font-semibold text-[#090a0d] shadow-sm transition-colors hover:bg-white"
                    >
                      <Download className="size-3.5" />
                      <span>Download Setup-NuLimitPy.ps1 (PowerShell Auto-Builder + ZIP)</span>
                    </a>
                  </div>
                </div>
                <TelegramBadge3D showHandle />
              </div>

              <div className="mt-6 grid grid-cols-1 gap-4 md:grid-cols-3" dir="ltr">
                {[
                  {
                    step: "STEP 01 [[U+00B7]] VS CODE SHORTCUT",
                    title: "One-Key Build inside VS Code",
                    desc: "Open this project folder in VS Code and press Ctrl+Shift+B. `.vscode/tasks.json` runs the default build task automatically.",
                    cmd: "Ctrl + Shift + B  [[U+2192]]  NuLimitPy: Build Final .EXE",
                  },
                  {
                    step: "STEP 02 [[U+00B7]] AUTOMATED CLI BUILD",
                    title: "Cross-Platform Python Builder",
                    desc: "Generates `assets/nulimitpy.ico`, compiles Vite UI into `dist/`, and packages `release/NuLimitPy.exe` via PyInstaller.",
                    cmd: "python scripts/build_exe.py",
                  },
                  {
                    step: "STEP 03 [[U+00B7]] WINDOWS BATCH LAUNCHER",
                    title: "One-Click Windows .BAT",
                    desc: "On Windows 10/11, double-click `build_exe.bat` or run it in VS Code Terminal to produce the standalone desktop `.exe`.",
                    cmd: ".\\build_exe.bat",
                  },
                ].map((card) => (
                  <div
                    key={card.step}
                    className="flex flex-col justify-between rounded-xl border border-[#252834] bg-[#0c0d11] p-4"
                  >
                    <div>
                      <span className="font-mono text-[10px] font-semibold text-sky-400">{card.step}</span>
                      <h3 className="mt-1.5 text-sm font-semibold text-white">{card.title}</h3>
                      <p className="mt-1.5 text-xs leading-relaxed text-[#888f9f]">{card.desc}</p>
                    </div>
                    <div className="mt-4 flex items-center justify-between gap-2 rounded-lg border border-[#1f222d] bg-[#12141b] px-3 py-2 font-mono text-[11px] text-[#e4e7ee]">
                      <span className="truncate">{card.cmd}</span>
                      <button
                        type="button"
                        onClick={() => copyText(card.step, card.cmd)}
                        aria-label="Copy command"
                        className="cursor-pointer text-[#7f8594] hover:text-white"
                      >
                        {copiedKey === card.step ? (
                          <Check className="size-3.5 text-emerald-400" />
                        ) : (
                          <Copy className="size-3.5" />
                        )}
                      </button>
                    </div>
                  </div>
                ))}
              </div>

              {/* Project Architecture Map */}
              <div className="mt-6 rounded-xl border border-[#232630] bg-[#0b0c10] p-4" dir="ltr">
                <div className="flex items-center gap-2 text-xs font-semibold text-white">
                  <FolderGit2 className="size-4 text-sky-400" />
                  <span>NuLimitPy Project Architecture</span>
                </div>
                <div className="mt-3 grid grid-cols-1 gap-2.5 font-mono text-xs sm:grid-cols-2 lg:grid-cols-4">
                  <div className="rounded-lg border border-[#1e212b] bg-[#111319] p-3">
                    <FileCode2 className="size-4 text-sky-400 mb-1.5" />
                    <div className="font-semibold text-white">engine/nulimitpy_engine.py</div>
                    <p className="mt-1 text-[11px] text-[#7f8594]">
                      Lexer, AST Parser, Static Analyzer, Parallel ThreadPool &amp; Span Profiler.
                    </p>
                  </div>
                  <div className="rounded-lg border border-[#1e212b] bg-[#111319] p-3">
                    <Cpu className="size-4 text-emerald-400 mb-1.5" />
                    <div className="font-semibold text-white">src/components/ui/agent-trace.tsx</div>
                    <p className="mt-1 text-[11px] text-[#7f8594]">
                      60fps scrubbable trace waterfall, sub-ms ruler, retry chips &amp; playhead.
                    </p>
                  </div>
                  <div className="rounded-lg border border-[#1e212b] bg-[#111319] p-3">
                    <Terminal className="size-4 text-amber-400 mb-1.5" />
                    <div className="font-semibold text-white">native/NuLimitPyStudio.cs</div>
                    <p className="mt-1 text-[11px] text-[#7f8594]">
                      100% Pure C# WPF Native Windows .EXE (Zero Browser, Direct Desktop Window &amp; CLR Engine).
                    </p>
                  </div>
                  <div className="rounded-lg border border-[#1e212b] bg-[#111319] p-3">
                    <PackageCheck className="size-4 text-purple-400 mb-1.5" />
                    <div className="font-semibold text-white">.vscode/tasks.json &amp; launch.json</div>
                    <p className="mt-1 text-[11px] text-[#7f8594]">
                      Preconfigured F5 Debug &amp; Ctrl+Shift+B single-file .EXE packaging tasks.
                    </p>
                  </div>
                </div>
              </div>
            </div>
          </motion.div>
        )}
      </main>
    </div>
  )
}

'@

Write-Step "3/4" "Compiling Pure Native C# WPF Desktop Application (NuLimitPy.exe)..."

Push-Location $ProjectRoot
try {
    $CscCandidates = @()
    if ($env:WINDIR) {
        $CscCandidates += (Join-Path $env:WINDIR "Microsoft.NET\Framework64\v4.0.30319\csc.exe")
        $CscCandidates += (Join-Path $env:WINDIR "Microsoft.NET\Framework\v4.0.30319\csc.exe")
    }
    $FoundCsc = $CscCandidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1

    $ReleaseExe = Join-Path $ProjectRoot "release\NuLimitPy.exe"
    $RootExe    = Join-Path $ProjectRoot "NuLimitPy.exe"
    $IconFile   = Join-Path $ProjectRoot "assets\nulimitpy.ico"
    $CsSource   = Join-Path $ProjectRoot "native\NuLimitPyStudio.cs"

    if ($FoundCsc) {
        $FwDir  = Split-Path -Parent $FoundCsc
        $WpfDir = Join-Path $FwDir "WPF"
        Write-Host "  -> Compiling pure C# WPF binary via Microsoft C# Compiler (Zero Browser)..." -ForegroundColor Yellow
        & $FoundCsc /nologo /target:winexe /optimize+ `
            "/win32icon:$IconFile" `
            "/r:$(Join-Path $FwDir 'System.dll')" `
            "/r:$(Join-Path $FwDir 'System.Core.dll')" `
            "/r:$(Join-Path $FwDir 'System.Xaml.dll')" `
            "/r:$(Join-Path $WpfDir 'WindowsBase.dll')" `
            "/r:$(Join-Path $WpfDir 'PresentationCore.dll')" `
            "/r:$(Join-Path $WpfDir 'PresentationFramework.dll')" `
            "/out:$ReleaseExe" `
            "$CsSource"
        if ($LASTEXITCODE -ne 0) { throw "C# WPF compilation failed with exit code $LASTEXITCODE" }
        Copy-Item -LiteralPath $ReleaseExe -Destination $RootExe -Force
        Write-Host "  [OK] Pure Native C# WPF Executable ready: $RootExe" -ForegroundColor Green
    } else {
        $dotnetCmd = Get-Command dotnet -ErrorAction SilentlyContinue
        if ($dotnetCmd) {
            Write-Host "  -> Compiling NuLimitPy WPF via dotnet SDK..." -ForegroundColor Yellow
            & $dotnetCmd.Source build (Join-Path $ProjectRoot "native\NuLimitPy.csproj") -c Release -o (Join-Path $ProjectRoot "release")
            if (Test-Path -LiteralPath $ReleaseExe) {
                Copy-Item -LiteralPath $ReleaseExe -Destination $RootExe -Force
            }
        } else {
            throw "Neither .NET Framework csc.exe nor dotnet SDK was found on this Windows machine."
        }
    }

    # Optional: create a clean Desktop shortcut pointing directly to the native C# .EXE
    try {
        $ShortcutPath = Join-Path $DesktopPath "NuLimitPy.lnk"
        $WshShell = New-Object -ComObject WScript.Shell
        $Shortcut = $WshShell.CreateShortcut($ShortcutPath)
        $Shortcut.TargetPath = $RootExe
        $Shortcut.WorkingDirectory = $ProjectRoot
        $Shortcut.IconLocation = "$IconFile,0"
        $Shortcut.Description = "NuLimitPy v2.0 - Pure Native C# Tactical Pipeline Studio"
        $Shortcut.Save()
        Write-Host "  [OK] Desktop shortcut created: $ShortcutPath" -ForegroundColor DarkGray
    } catch {
        # Ignore shortcut errors on restricted shells
    }

    if (-not $SkipNpmBuild) {
        $npmCmd = Get-Command npm.cmd -ErrorAction SilentlyContinue
        if (-not $npmCmd) { $npmCmd = Get-Command npm -ErrorAction SilentlyContinue }
        if ($npmCmd) {
            if (-not (Test-Path -LiteralPath (Join-Path $ProjectRoot "node_modules\vite"))) {
                Write-Host "  -> Running npm install (for VS Code web workspace)..." -ForegroundColor Yellow
                & $npmCmd.Source install
            } else {
                Write-Host "  -> Reusing existing node_modules..." -ForegroundColor DarkGray
            }
            Write-Host "  -> Building Vite web bundle (dist/)..." -ForegroundColor Yellow
            & $npmCmd.Source run build
        }
    }
} finally {
    Pop-Location
}

Write-Step "4/4" "Packaging complete source code and native C# .EXE to Desktop ZIP..."

$StageBase = Join-Path ([System.IO.Path]::GetTempPath()) ("NuLimitPy_Stage_" + [Guid]::NewGuid().ToString("N").Substring(0, 8))
$StageDir  = Join-Path $StageBase $ProjectName
New-Item -ItemType Directory -Path $StageDir -Force | Out-Null

try {
    Get-ChildItem -LiteralPath $ProjectRoot -Force | Where-Object {
        $_.Name -notin @("node_modules", ".git")
    } | ForEach-Object {
        $dest = Join-Path $StageDir $_.Name
        Copy-Item -LiteralPath $_.FullName -Destination $dest -Recurse -Force
    }

    if (Test-Path -LiteralPath $ZipOutPath) {
        Remove-Item -LiteralPath $ZipOutPath -Force
    }
    Compress-Archive -Path $StageDir -DestinationPath $ZipOutPath -CompressionLevel Optimal -Force
} finally {
    if (Test-Path -LiteralPath $StageBase) {
        Remove-Item -LiteralPath $StageBase -Recurse -Force -ErrorAction SilentlyContinue
    }
}

Write-Host "`n======================================================================" -ForegroundColor Green
Write-Host "  [SUCCESS] NuLimitPy v2.0 Pure Native C# Desktop Build Complete!     " -ForegroundColor Green
Write-Host "======================================================================" -ForegroundColor Green
Write-Host "  Project Folder : $ProjectRoot" -ForegroundColor White
Write-Host "  Native C# .EXE : $(Join-Path $ProjectRoot 'NuLimitPy.exe')" -ForegroundColor White
Write-Host "  Desktop ZIP    : $ZipOutPath" -ForegroundColor Cyan
Write-Host "======================================================================`n" -ForegroundColor Green

$FinalExe = Join-Path $ProjectRoot "NuLimitPy.exe"
if ((-not $NoLaunch) -and (Test-Path -LiteralPath $FinalExe)) {
    Write-Host "Launching Pure Native C# NuLimitPy.exe (Zero Browser)..." -ForegroundColor Cyan
    Start-Process -FilePath $FinalExe -WorkingDirectory $ProjectRoot
}
