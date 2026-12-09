param([string]$Action = "home")
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;using System.Runtime.InteropServices;
public class DPI { [DllImport("user32.dll")] public static extern bool SetProcessDPIAware(); }
"@
[DPI]::SetProcessDPIAware() | Out-Null
Add-Type @"
using System;using System.Runtime.InteropServices;
public class G {
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x,int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f,uint x,uint y,uint d,int e);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L,T,R,B; }
  public static void Click(int x,int y){
    SetCursorPos(x,y); System.Threading.Thread.Sleep(120);
    mouse_event(0x0002,0,0,0,0); System.Threading.Thread.Sleep(60);
    mouse_event(0x0004,0,0,0,0); System.Threading.Thread.Sleep(250);
  }
}
"@
function Shot($path){
  $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
  $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.CopyFromScreen($b.X,$b.Y,0,0,$bmp.Size)
  $bmp.Save($path,[System.Drawing.Imaging.ImageFormat]::Png)
  $g.Dispose(); $bmp.Dispose()
}
Add-Type -AssemblyName System.Windows.Forms
$p = Start-Process -FilePath ".\build-win\KCBS-2-Player.exe" -PassThru
Start-Sleep -Seconds 6
$p.Refresh(); $h = $p.MainWindowHandle
[G]::SetForegroundWindow($h) | Out-Null
Start-Sleep -Milliseconds 600
$r = New-Object G+RECT; [G]::GetWindowRect($h,[ref]$r) | Out-Null
Write-Output ("WINDOW {0},{1} {2}x{3}" -f $r.L,$r.T,($r.R-$r.L),($r.B-$r.T))
Shot "$PWD\docs\gui-1-home.png"
if ($Action -ne "home") {
  # Player tab is the second button in the top bar
  [G]::Click($r.L + 118, $r.T + 58)
  Start-Sleep -Milliseconds 800
  Shot "$PWD\docs\gui-2-player.png"
  [G]::Click($r.L + 60, $r.T + 58)
  Start-Sleep -Milliseconds 600
  Shot "$PWD\docs\gui-3-back-home.png"
}
$p.Kill()
Write-Output "OK"
