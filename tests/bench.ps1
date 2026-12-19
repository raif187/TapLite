# TapLite Browser-Benchmark - ausschliesslich lokale Testseite (tests\testpage.html), eigenes Edge-Profil.
param([int[]]$Totals=@(60,120,250,500,1000,2000,0),[int[]]$Modes=@(1,2,3,4),[int]$Secs=6,[string]$Out='C:\Klicker\build\bench.csv')
$ErrorActionPreference='Stop'
Add-Type @'
using System; using System.Runtime.InteropServices; using System.Text;
public class W {
 [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr c);
 [DllImport("user32.dll")] public static extern bool SetCursorPos(int x,int y);
 [DllImport("user32.dll")] public static extern void mouse_event(uint f,int x,int y,uint d,UIntPtr e);
 [DllImport("user32.dll")] public static extern void keybd_event(byte vk,byte sc,uint f,UIntPtr e);
[DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string c,string t);
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h,out RECT r);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h,StringBuilder s,int n);
 [StructLayout(LayoutKind.Sequential)] public struct RECT{public int l,t,r,b;}
}
'@
[W]::SetProcessDpiAwarenessContext([IntPtr](-4))|Out-Null
function Key($vk){ [W]::keybd_event($vk,0,0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 40; [W]::keybd_event($vk,0,2,[UIntPtr]::Zero); Start-Sleep -Milliseconds 120 }
function Title($h){ $s=New-Object Text.StringBuilder 300; [W]::GetWindowText($h,$s,300)|Out-Null; $s.ToString() }
function Drag($x0,$y0,$x1,$y1){ [W]::SetCursorPos($x0,$y0)|Out-Null; Start-Sleep -Milliseconds 150; [W]::mouse_event(2,0,0,0,[UIntPtr]::Zero); 1..10|%{ [W]::SetCursorPos([int]($x0+($x1-$x0)*$_/10),[int]($y0+($y1-$y0)*$_/10))|Out-Null; Start-Sleep -Milliseconds 30 }; [W]::mouse_event(4,0,0,0,[UIntPtr]::Zero); Start-Sleep -Milliseconds 300 }
function EdgePids { Get-CimInstance Win32_Process -Filter "Name='msedge.exe'" | Where-Object CommandLine -match 'TapLiteBenchProfile' | Select-Object -ExpandProperty ProcessId }
function KillBench { Get-Process TapLite_bench -ErrorAction SilentlyContinue | Stop-Process -Force; EdgePids | % { Stop-Process -Id $_ -Force -ErrorAction SilentlyContinue }; Start-Sleep -Milliseconds 800 }
$rows=@(); $ncpu=[Environment]::ProcessorCount
foreach($total in $Totals){ foreach($mode in $Modes){
  KillBench
  Start-Process 'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe' -ArgumentList '--user-data-dir=C:\Klicker\build\TapLiteBenchProfile','--no-first-run','--no-default-browser-check','--disable-extensions','--app=file:///C:/Klicker/tests/testpage.html','--window-position=60,20','--window-size=480,900'
  $hwnd=$null; $sw=[Diagnostics.Stopwatch]::StartNew()
  while(-not $hwnd -and $sw.Elapsed.TotalSeconds -lt 20){ Start-Sleep -Milliseconds 300; foreach($id in (EdgePids)){ $p=Get-Process -Id $id -ErrorAction SilentlyContinue; if($p -and $p.MainWindowHandle -ne 0 -and $p.MainWindowTitle -like 'TapLite Testseite*'){ $hwnd=$p.MainWindowHandle } } }
  if(-not $hwnd){ throw 'Testseite nicht gefunden' }
  Start-Sleep -Milliseconds 1200
  $r=New-Object W+RECT; [W]::GetWindowRect($hwnd,[ref]$r)|Out-Null; $w=$r.r-$r.l; $h=$r.b-$r.t
  $rl=$r.l+[int]($w*0.25); $rr=$r.l+[int]($w*0.75); $rt=$r.t+[int]($h*0.3); $rb=$r.t+[int]($h*0.7)
  $tl=Start-Process C:\Klicker\build\TapLite_bench.exe -ArgumentList '--browser',"--total=$total" -PassThru; Start-Sleep -Milliseconds 1500
  Drag $rl $rt $rr $rb; Start-Sleep -Milliseconds 400
  Key 0x77; $run=[Diagnostics.Stopwatch]::StartNew()   # F8 Start
  for($i=1;$i -lt $mode;$i++){ Key 0x76 }   # F7: Modus weiterschalten (live)
  Start-Sleep -Milliseconds 1500            # Einschwingen
  $tl.Refresh(); $pids=EdgePids; $e0=@{}; foreach($id in $pids){ $q=Get-Process -Id $id -ErrorAction SilentlyContinue; if($q){$e0[$id]=$q.TotalProcessorTime.TotalMilliseconds} }
  $c0=$tl.TotalProcessorTime.TotalMilliseconds
  $t0=Title $hwnd; $d0=if($t0 -match 'down=(\d+)'){[int]$Matches[1]}else{0}
  $twnd=[W]::FindWindow("TapLiteMain",$null)
  $clock=[Diagnostics.Stopwatch]::StartNew(); Start-Sleep -Seconds $Secs
  $tl.Refresh(); $c1=$tl.TotalProcessorTime.TotalMilliseconds; $ws=$tl.WorkingSet64/1MB; $pm=$tl.PrivateMemorySize64/1MB
  $e1=0;$ew=0; foreach($id in (EdgePids)){ $q=Get-Process -Id $id -ErrorAction SilentlyContinue; if($q){ $ew+=$q.WorkingSet64/1MB; if($e0.ContainsKey($id)){ $e1+=$q.TotalProcessorTime.TotalMilliseconds-$e0[$id] } } }
  $el=$clock.Elapsed.TotalSeconds
  $runSec=$run.Elapsed.TotalSeconds; $pre=Title $twnd; $abort=($pre -match "Klicks gesendet . (.+)$"); if($abort){$abortMsg=$Matches[1]}else{$abortMsg=""}; if(-not $abort){ Key 0x77 }   # F8 Stopp
  Start-Sleep -Milliseconds 1500
  $tt=Title $twnd; $sent=if($tt -match '(\d+) Klicks'){[long]$Matches[1]}else{-1}
  $pt=Title $hwnd
  $down=[int]($pt -replace '.*down=(\d+).*','$1'); $click=[int]($pt -replace '.*click=(\d+).*','$1')
  $xr=$pt -replace '.*x=(\d+)\.\.(\d+) y=(\d+)\.\.(\d+).*','$1 $2 $3 $4'; $xa=$xr -split ' ' | % {[int]$_}
  $ic=[Globalization.CultureInfo]::InvariantCulture
  function Num($s,$k){ $v=0.0; if($s -match ($k+'=([\d.]+)')){ [double]::TryParse($Matches[1],[Globalization.NumberStyles]::Float,$ic,[ref]$v)|Out-Null }; $v }
  $gap=Num $pt 'gap'; $cv=Num $pt 'cv'
  $inside=($xa[0] -ge $rl-3 -and $xa[1] -le $rr+3 -and $xa[2] -ge $rt-3 -and $xa[3] -le $rb+3)
  $rows+=[pscustomobject]@{Total=$total;Modus=$mode;Gesendet=$sent;Empfangen=$down;Click=$click;Verloren=($sent-$down);VerlustProzent=[math]::Round(100.0*($sent-$down)/[math]::Max($sent,1),2);
    TapLiteCpuProzentKern=[math]::Round(100*($c1-$c0)/($el*1000),1);EdgeCpuProzentKern=[math]::Round(100*$e1/($el*1000),1);TapLiteWS_MB=[math]::Round($ws,1);TapLitePrivat_MB=[math]::Round($pm,1);EdgeWS_MB=[math]::Round($ew,0);
    GapMax_ms=$gap;CV=$cv;ImBereich=$inside;Abbruch=$abortMsg;LaufSek=[math]::Round($runSec,2);SendeRate=[math]::Round($sent/$runSec,1);EmpfRate=[math]::Round($down/$runSec,1)}
  $x=$rows[-1]; "{0,5} M{1} gesendet={2,7} empfangen={3,7} verloren={4,6} ({5}%) CPU TapLite={6}% Edge={7}% gap={8}ms cv={9} imBereich={10} Rate s/e={11}/{12}" -f $total,$mode,$x.Gesendet,$x.Empfangen,$x.Verloren,$x.VerlustProzent,$x.TapLiteCpuProzentKern,$x.EdgeCpuProzentKern,$x.GapMax_ms,$x.CV,$x.ImBereich,$x.SendeRate,$x.EmpfRate
  $rows | Export-Csv $Out -NoTypeInformation -Encoding UTF8
  KillBench
}}
