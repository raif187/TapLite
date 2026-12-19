# TapLite Funktionstests - ausschliesslich gegen die lokale Testoberflaeche (build\testsurface.exe)
$ErrorActionPreference='Stop'
Add-Type @'
using System; using System.Runtime.InteropServices; using System.Text;
public class W {
 [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr c);
 [DllImport("user32.dll")] public static extern bool SetCursorPos(int x,int y);
 [DllImport("user32.dll")] public static extern bool GetCursorPos(out POINT p);
 [DllImport("user32.dll")] public static extern void mouse_event(uint f,int x,int y,uint d,UIntPtr e);
 [DllImport("user32.dll")] public static extern void keybd_event(byte vk,byte sc,uint f,UIntPtr e);
 [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h,ref POINT p);
 [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h,out RECT r);
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h,out RECT r);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr a,int x,int y,int w,int hh,uint f);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h,StringBuilder s,int n);
 [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [StructLayout(LayoutKind.Sequential)] public struct POINT{public int x,y;}
 [StructLayout(LayoutKind.Sequential)] public struct RECT{public int l,t,r,b;}
}
'@
[W]::SetProcessDpiAwarenessContext([IntPtr](-4)) | Out-Null
function Key($vk){ [W]::keybd_event($vk,0,0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 40; [W]::keybd_event($vk,0,2,[UIntPtr]::Zero); Start-Sleep -Milliseconds 80 }
function Title($p){ $p.Refresh(); $s=New-Object Text.StringBuilder 256; [W]::GetWindowText($p.MainWindowHandle,$s,256)|Out-Null; $s.ToString() }
function Count($p){ if((Title $p) -match 'n=(\d+)'){[int]$Matches[1]}else{0} }
function Drag($x0,$y0,$x1,$y1){ [W]::SetCursorPos($x0,$y0)|Out-Null; Start-Sleep -Milliseconds 150; [W]::mouse_event(2,0,0,0,[UIntPtr]::Zero); 1..10|%{ [W]::SetCursorPos([int]($x0+($x1-$x0)*$_/10),[int]($y0+($y1-$y0)*$_/10))|Out-Null; Start-Sleep -Milliseconds 30 }; [W]::mouse_event(4,0,0,0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 300 }
$res=@(); function Rep($n,$ok,$d){ $script:res+=[pscustomobject]@{Test=$n;Ergebnis=$(if($ok){'BESTANDEN'}else{'FEHLGESCHLAGEN'});Detail=$d}; "{0,-40} {1,-15} {2}" -f $n,$(if($ok){'BESTANDEN'}else{'FEHLGESCHLAGEN'}),$d }
Get-Process TapLite,testsurface -ErrorAction SilentlyContinue | Stop-Process -Force

$ts=Start-Process C:\Klicker\build\testsurface.exe -PassThru; Start-Sleep -Milliseconds 800; $ts.Refresh()
$pt=New-Object W+POINT; [W]::ClientToScreen($ts.MainWindowHandle,[ref]$pt)|Out-Null
$sw=[Diagnostics.Stopwatch]::StartNew()
$tl=Start-Process C:\Klicker\Release\TapLite.exe -PassThru
while(-not $tl.MainWindowHandle -or $tl.MainWindowHandle -eq 0){ Start-Sleep -Milliseconds 10; $tl.Refresh(); if($sw.ElapsedMilliseconds -gt 5000){break} }
$startMs=$sw.ElapsedMilliseconds; Rep 'Programmstart (Fenster sichtbar)' ($startMs -lt 1000) "$startMs ms"
Start-Sleep -Milliseconds 1200
# Bereich waehlen: 300x200 ab Client+(100,100)
$rx0=$pt.x+100;$ry0=$pt.y+100;$rx1=$pt.x+400;$ry1=$pt.y+300
Drag $rx0 $ry0 $rx1 $ry1
[W]::SetForegroundWindow($tl.MainWindowHandle)|Out-Null; Start-Sleep -Milliseconds 300
# Modus x Frequenz: Rate auf 10 (Standard), Modus per Taste
Key 0x77; Start-Sleep -Milliseconds 600
foreach($mode in 1..4){
  if($mode -gt 1){ Key 0x76 }   # F7 = Modus weiter (live waehrend des Betriebs)
  Start-Sleep -Milliseconds 500; $c0=Count $ts; $t0=[Diagnostics.Stopwatch]::StartNew(); Start-Sleep -Seconds 5; $c1=Count $ts; $el=$t0.Elapsed.TotalSeconds
  $rate=($c1-$c0)/$el; $exp=$mode*10
  Rep "Modus $mode Finger @10/s live (soll ~$exp/s)" ([math]::Abs($rate-$exp) -le $exp*0.08) ("gemessen {0:N1}/s" -f $rate)
}
Key 0x77; Start-Sleep -Milliseconds 500
# Bereichsgrenzen
$t=Title $ts; $t -match 'x=(\d+)\.\.(\d+) y=(\d+)\.\.(\d+)'|Out-Null
$ok=([int]$Matches[1] -ge 100 -and [int]$Matches[2] -lt 400 -and [int]$Matches[3] -ge 100 -and [int]$Matches[4] -lt 300) -and [int]$Matches[2]-[int]$Matches[1] -gt 200
Rep 'Klicks nur im Bereich (Client 100..400/100..300)' $ok $t
# Live-Aenderung Frequenz
Key 0x77; Start-Sleep -Seconds 1; Key 0x76; 1..10|%{Key 0x75}  # live: Modus 4->1, Tempo 10->20
$c0=Count $ts; $t0=[Diagnostics.Stopwatch]::StartNew(); Start-Sleep -Seconds 4; $c1=Count $ts; $rate=($c1-$c0)/$t0.Elapsed.TotalSeconds; Key 0x77; Start-Sleep -Milliseconds 400
Rep 'Live-Frequenz 10->20/s (1 Finger)' ([math]::Abs($rate-20) -le 2) ("gemessen {0:N1}/s" -f $rate)
# Not-Aus
Key 0x77; Start-Sleep -Milliseconds 800; $c0=Count $ts; Key 0x78; Start-Sleep -Milliseconds 100; $c1=Count $ts; Start-Sleep -Milliseconds 1000; $c2=Count $ts
Rep 'Not-Aus F9 stoppt sofort' ($c2-$c1 -le 0 -and $c1-$c0 -ge 0) "Klicks nach F9: $($c2-$c1)"
# Zielfenster verschieben -> sicherer Stopp
Key 0x77; Start-Sleep -Milliseconds 800; [W]::SetWindowPos($ts.MainWindowHandle,[IntPtr]::Zero,140,130,0,0,0x0001 -bor 0x0004)|Out-Null; Start-Sleep -Milliseconds 800; $c1=Count $ts; Start-Sleep -Milliseconds 1000; $c2=Count $ts
Rep 'Zielfenster verschoben -> Stopp' ($c2 -eq $c1) "Klicks danach: $($c2-$c1)"
$res | Export-Csv C:\Klicker\build\testresults.csv -NoTypeInformation -Encoding UTF8
