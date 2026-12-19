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
$tl=Start-Process C:\Klicker\Release\TapLite.exe -PassThru; Start-Sleep -Milliseconds 1500
Drag ($pt.x+100) ($pt.y+100) ($pt.x+400) ($pt.y+300); Start-Sleep -Milliseconds 500
# Ressourcen im Leerlauf (10 s)
$tl.Refresh(); $cpu0=$tl.TotalProcessorTime; Start-Sleep -Seconds 10; $tl.Refresh(); $idle=($tl.TotalProcessorTime-$cpu0).TotalMilliseconds/10000/[Environment]::ProcessorCount*100
$ws=$tl.WorkingSet64/1MB; $pm=$tl.PrivateMemorySize64/1MB
Rep 'Leerlauf CPU' ($idle -lt 0.5) ("{0:N3} % (gesamt, {1} Kerne), WorkingSet {2:N1} MB, Private {3:N1} MB" -f $idle,[Environment]::ProcessorCount,$ws,$pm)
# Maximalrate 4 Finger x 30/s = 120/s
[W]::SetForegroundWindow($tl.MainWindowHandle)|Out-Null; Key 0x77; Start-Sleep -Milliseconds 300
Key 0x76;Key 0x76;Key 0x76; 1..20|%{Key 0x75}   # 4 Finger, Tempo 30
$tl.Refresh(); $cpu0=$tl.TotalProcessorTime; $c0=Count $ts; $t0=[Diagnostics.Stopwatch]::StartNew(); Start-Sleep -Seconds 8; $c1=Count $ts; $el=$t0.Elapsed.TotalSeconds
$tl.Refresh(); $busy=($tl.TotalProcessorTime-$cpu0).TotalMilliseconds/($el*1000)/[Environment]::ProcessorCount*100; $ws=$tl.WorkingSet64/1MB; $pm=$tl.PrivateMemorySize64/1MB
$rate=($c1-$c0)/$el
Rep 'Maximalrate 4x30 = 120/s' ([math]::Abs($rate-120) -le 6) ("gemessen {0:N1}/s" -f $rate)
Rep 'Betrieb CPU/RAM bei 120/s' ($busy -lt 5 -and $ws -lt 15) ("TapLite CPU {0:N2} % (gesamt), WorkingSet {1:N1} MB, Private {2:N1} MB" -f $busy,$ws,$pm)
# Mausbewegung stoppt
$p=New-Object W+POINT; [W]::SetCursorPos(50,50)|Out-Null; Start-Sleep -Milliseconds 600; $c1=Count $ts; Start-Sleep -Milliseconds 800; $c2=Count $ts
Rep 'Manuelle Mausbewegung -> Stopp' ($c2 -eq $c1) "Klicks danach: $($c2-$c1)"
# Beenden waehrend Betrieb
Key 0x77; Start-Sleep -Milliseconds 800; $c0=Count $ts; $sw=[Diagnostics.Stopwatch]::StartNew(); [W]::PostMessage($tl.MainWindowHandle,0x10,[IntPtr]::Zero,[IntPtr]::Zero)|Out-Null
$tl.WaitForExit(3000)|Out-Null; $exitMs=$sw.ElapsedMilliseconds; Start-Sleep -Milliseconds 800; $c1=Count $ts; Start-Sleep -Milliseconds 800; $c2=Count $ts
Rep 'Schliessen waehrend Betrieb' ($tl.HasExited -and $exitMs -lt 1000 -and $c2 -eq $c1) "Prozess beendet nach $exitMs ms, Klicks nach Ende: $($c2-$c1)"
Get-Process testsurface -ErrorAction SilentlyContinue | Stop-Process -Force
$res | Export-Csv C:\Klicker\build\testresults2.csv -NoTypeInformation -Encoding UTF8
