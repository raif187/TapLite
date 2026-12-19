# Echter Klicklauf im Zufallsmodus, nur gegen build\testsurface.exe. Uebernimmt Maus/Tastatur (ca. 1 Minute).
# Bricht ab, wenn TapLite oder die Testflaeche schon laufen; beendet nur selbst gestartete Prozesse.
$ErrorActionPreference='Stop'
if(Get-Process TapLite,testsurface -ErrorAction SilentlyContinue){ throw 'TapLite oder testsurface laeuft bereits - bitte zuerst schliessen.' }
$root=Split-Path $PSScriptRoot
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices; using System.Text;
public class W {
 [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr c);
 [DllImport("user32.dll")] public static extern bool SetCursorPos(int x,int y);
 [DllImport("user32.dll")] public static extern void mouse_event(uint f,int x,int y,uint d,UIntPtr e);
 [DllImport("user32.dll")] public static extern void keybd_event(byte vk,byte sc,uint f,UIntPtr e);
 [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h,ref POINT p);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr a,int x,int y,int w,int hh,uint f);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern IntPtr WindowFromPoint(POINT p);
 [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h,out uint pid);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h,StringBuilder s,int n);
 [StructLayout(LayoutKind.Sequential)] public struct POINT{public int x,y;}
}
'@
[W]::SetProcessDpiAwarenessContext([IntPtr](-4)) | Out-Null
$own=@()
function Key($vk){ [W]::keybd_event($vk,0,0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 40; [W]::keybd_event($vk,0,2,[UIntPtr]::Zero); Start-Sleep -Milliseconds 80 }
function Guard($x,$y){ $p=New-Object W+POINT; $p.x=$x; $p.y=$y; $id=0; [W]::GetWindowThreadProcessId([W]::WindowFromPoint($p),[ref]$id)|Out-Null
  if($script:own.Id -notcontains $id){ throw "Fremdes Fenster bei $x,$y - Abbruch ohne Klick." } }
function Drag($x0,$y0,$x1,$y1){ [W]::SetCursorPos($x0,$y0)|Out-Null; Start-Sleep -Milliseconds 200; Guard $x0 $y0; [W]::mouse_event(2,0,0,0,[UIntPtr]::Zero)
  1..10|%{ [W]::SetCursorPos([int]($x0+($x1-$x0)*$_/10),[int]($y0+($y1-$y0)*$_/10))|Out-Null; Start-Sleep -Milliseconds 30 }; [W]::mouse_event(4,0,0,0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 300 }
function Text($h){ $s=New-Object Text.StringBuilder 256; [W]::GetWindowText($h,$s,256)|Out-Null; $s.ToString() }
function Count($p){ if($p.HasExited){ throw "Testflaeche wurde beendet. TapLite: $(Text $script:hTl)" }; if((Text $script:hTs) -match 'n=(\d+)'){[int]$Matches[1]}else{0} }
function Rates($p,$n){ $sw=[Diagnostics.Stopwatch]::StartNew(); $c=Count $p; $t=0.0
  foreach($i in 1..$n){ Start-Sleep -Milliseconds 1000; $c2=Count $p; $t2=$sw.Elapsed.TotalSeconds; $title=Text $script:hTl
    # Titel mit zweitem Trennpunkt = Stoppmeldung
    if(($title.Split([char]0x00B7)).Count -gt 2){ Write-Host "Lauf nach $i s gestoppt: $title"; break }
    [math]::Round(($c2-$c)/($t2-$t),1); $c=$c2; $t=$t2 } }
function Rep($n,$ok,$d){ "{0,-45} {1,-15} {2}" -f $n,$(if($ok){'BESTANDEN'}else{'FEHLGESCHLAGEN'}),$d }
try {
  $ts=Start-Process "$root\build\testsurface.exe" -PassThru; $own+=$ts; Start-Sleep -Milliseconds 1000; $ts.Refresh(); $hTs=$ts.MainWindowHandle
  $pt=New-Object W+POINT; [W]::ClientToScreen($ts.MainWindowHandle,[ref]$pt)|Out-Null
  [W]::SetWindowPos($ts.MainWindowHandle,[IntPtr](-1),0,0,0,0,3)|Out-Null
  $tl=Start-Process "$root\Release\TapLite.exe" -PassThru; $own+=$tl; Start-Sleep -Milliseconds 1500; $tl.Refresh()
  Drag ($pt.x+60) ($pt.y+60) ($pt.x+300) ($pt.y+240)          # Testbereich aufziehen
  $tl.Refresh(); $h=$tl.MainWindowHandle; $hTl=$h; $s=[W]::GetDpiForWindow($h)/96.0
  [W]::SetWindowPos($h,[IntPtr](-1),[int]($pt.x+340*$s),$pt.y,0,0,1)|Out-Null; Start-Sleep -Milliseconds 400
  $o=New-Object W+POINT; [W]::ClientToScreen($h,[ref]$o)|Out-Null
  function Px($x){ [int]($o.x+$x*$s) }; function Py($y){ [int]($o.y+$y*$s) }
  function SliderX($v){ Px (44+272*($v-1)/29) }
  Drag (Px 142) (Py 271) (Px 142) (Py 271)                    # Profil "Zufall"
  # 1) Zufall 5..12, ein Finger
  Key 0x77; Start-Sleep -Milliseconds 800; $r=@(Rates $ts 45); Key 0x77; Start-Sleep -Milliseconds 500
  $min=($r|Measure-Object -Min).Minimum; $max=($r|Measure-Object -Max).Maximum
  "Raten je Sekunde: $($r -join ' ')"
  Rep 'Zufall 5..12: Tempo bleibt im Bereich' ($min -ge 4 -and $max -le 13) "min $min, max $max"
  Rep 'Zufall 5..12: Tempo schwankt' (($max-$min) -ge 2) "Spanne $([math]::Round($max-$min,1))"
  # 2) Min-Griff mit der Maus auf 20 ziehen: schiebt Max mit
  Drag (SliderX 5) (Py 234) (SliderX 20) (Py 234)
  $bmp=New-Object Drawing.Bitmap ([int](360*$s)),([int](484*$s)); $g=[Drawing.Graphics]::FromImage($bmp); $g.CopyFromScreen($o.x,$o.y,0,0,$bmp.Size); $bmp.Save("$root\build\shot_zufall_lauf.png"); $g.Dispose(); $bmp.Dispose()
  Key 0x77; Start-Sleep -Milliseconds 800; $r=@(Rates $ts 5); $avg=($r|Measure-Object -Average).Average
  Rep 'Griff gezogen: 20..20 ergibt 20/s' ([math]::Abs($avg-20) -le 1.5) ("gemessen {0:N1}/s" -f $avg)
  # 3) F6 dreimal im Betrieb: 23..23
  1..3|%{ Key 0x75 }; Start-Sleep -Milliseconds 500; $r=@(Rates $ts 5); $avg=($r|Measure-Object -Average).Average
  Rep 'F6 x3 im Betrieb ergibt 23/s' ([math]::Abs($avg-23) -le 1.8) ("gemessen {0:N1}/s" -f $avg)
  # 4) Not-Aus
  Key 0x78; Start-Sleep -Milliseconds 300; $c1=Count $ts; Start-Sleep -Seconds 1; $c2=Count $ts
  Rep 'Not-Aus F9 im Zufallsmodus' ($c2 -eq $c1) "Klicks danach: $($c2-$c1)"
} finally {
  Key 0x78
  $own | Where-Object { -not $_.HasExited } | ForEach-Object { Stop-Process -Id $_.Id -Force }
}
