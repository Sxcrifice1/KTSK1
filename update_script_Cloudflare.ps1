# =============================================================================
# REPRODUTOR DE ANIMAÇÃO ASCII - CAVALO, LOGOS E BARRINHA DE PROGRESSO
# COMPATÍVEL COM WINDOWS 10 (conhost) E WINDOWS 11 (Windows Terminal)
# =============================================================================

# Garante que os caracteres especiais do seu texto funcionem perfeitamente
[console]::OutputEncoding = [System.Text.Encoding]::UTF8

# 1. MAGIA PARA MUDAR O TAMANHO DA FONTE E BLOQUEAR BOTÕES DA JANELA VIA C#
$code = @"
using System;
using System.Runtime.InteropServices;

public class ConsoleHelper {
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    public struct CONSOLE_FONT_INFOEX {
        public uint cbSize;
        public uint nFont;
        public short dwFontSizeX;
        public short dwFontSizeY;
        public int FontFamily;
        public int FontWeight;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)]
        public string FaceName;
    }
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern IntPtr GetStdHandle(int nStdHandle);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern bool GetCurrentConsoleFontEx(IntPtr hConsoleOutput, bool bMaximumWindow, ref CONSOLE_FONT_INFOEX lpConsoleCurrentFontEx);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern bool SetCurrentConsoleFontEx(IntPtr hConsoleOutput, bool bMaximumWindow, ref CONSOLE_FONT_INFOEX lpConsoleCurrentFontEx);
    
    public static void SetFontSize(short width, short height) {
        IntPtr hnd = GetStdHandle(-11);
        CONSOLE_FONT_INFOEX info = new CONSOLE_FONT_INFOEX();
        info.cbSize = (uint)Marshal.SizeOf(info);
        if (GetCurrentConsoleFontEx(hnd, false, ref info)) {
            info.dwFontSizeX = width;
            info.dwFontSizeY = height;
            info.FaceName = "Consolas";
            SetCurrentConsoleFontEx(hnd, false, ref info);
        }
    }

    public const int GWL_STYLE = -16;
    public const int WS_MINIMIZEBOX = 0x00020000;
    public const int WS_MAXIMIZEBOX = 0x00010000;
    public const int WS_SYSMENU = 0x00080000;

    [DllImport("user32.dll", SetLastError = true)]
    public static extern IntPtr GetWindowLongPtr(IntPtr hWnd, int nIndex);
    [DllImport("user32.dll")]
    public static extern IntPtr SetWindowLongPtr(IntPtr hWnd, int nIndex, IntPtr dwNewLong);
    [DllImport("kernel32.dll")]
    public static extern IntPtr GetConsoleWindow();

    public static void DisableWindowControls() {
        IntPtr hWnd = GetConsoleWindow();
        if (hWnd == IntPtr.Zero) return;
        long style = (long)GetWindowLongPtr(hWnd, GWL_STYLE);
        style &= ~(WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU);
        SetWindowLongPtr(hWnd, GWL_STYLE, (IntPtr)style);
    }
}
"@
Add-Type -TypeDefinition $code -ErrorAction SilentlyContinue

[ConsoleHelper]::SetFontSize(0, 14)

# 2. CONFIGURAÇÃO DA JANELA DO TERMINAL
$host.UI.RawUI.WindowTitle = "CLYDES: Instalando Plugin..."
[console]::CursorVisible = $false
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

$larguraJanela = 120
$alturaJanela = 65
try {
    # No Windows 11 o PowerShell tende a ignorar o BufferSize se for menor que a janela.
    # Vamos setar um buffer confortável e depois a janela.
    $bs = $host.UI.RawUI.BufferSize
    $bs.Width = $larguraJanela
    $bs.Height = 100
    $host.UI.RawUI.BufferSize = $bs
    
    $ws = $host.UI.RawUI.WindowSize
    $ws.Width = $larguraJanela
    $ws.Height = $alturaJanela
    $host.UI.RawUI.WindowSize = $ws
}
catch {}

[ConsoleHelper]::SetFontSize(8, 14)
Clear-Host
[ConsoleHelper]::DisableWindowControls()

# ANSI Escape Codes (funciona no Win10 e Win11)
$ESC = [char]27
$CYAN = "$ESC[96m"
$DARKCYAN = "$ESC[36m"
$WHITE = "$ESC[97m"
$GREEN = "$ESC[92m"
$RED = "$ESC[91m"
$RESET = "$ESC[0m"

# =============================================================================
# 3. FRAMES E ARTES ASCII - OTIMIZADOS PARA 120 COLUNAS
# =============================================================================

$animacao = @(
    @'
                                                                                                    
                                                                                                    
                                                                                    ░               
                                                                              ░░▒▒▓▓▒▒░▒░           
                                                                      ░░░░▒▒▒▒▒▓▓▓▓▓▓▓▒▓▓▒          
                                                  ░▒▒▒▒▒▒░░▒▒▒▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▒▓▓▓▒░░▒▓▓▓░         
                                                   ▒▒▒░░░ ▒▓▓▓▓▓▒▒▓▓▓▓▓▓▓▓▒▒▓▓▓▓▓▓░    ░▒▓▓         
                                                          ░▒▓▓▓▓▒▒▓▓▓▓▓▓▓▓▒▒▓▓▓▓▒░       ░░         
                                                         ░▒▒▒▓▓▓▓░░▒▒▒▒▒▒▓▒▒▒▓▒▒▒▒░                
                                                        ░▒▓▒░░▓▓▒               ░░░░▒               
                                                      ░▓▒░░  ▒▓░                  ░▒░               
                                                     ░▒░    ░▓░                   ░▒▒░              
                                                    ▒▒        ▒░                      ▒▒▒           
                                                    ░▒░        ░░▒░                     ░           
                                                                                                    
                                                                                                    
'@
    ,
    @'
                                                                                                    
                                                                                                    
                                                                                                    
                                                                              ░░▒▒▓▓▓▓▒▒▒░          
                                                                        ░░▒▒▒▒▒▒▒▒▓▓▓▓▒▓▓▒          
                                                  ▒▒▓▓▒▒▒░▒▒▓▓▓▓▒▒▒▒▒▒▓▓▓▓▓▓▓▓▓▒▒▓▓▒░░░▒▓▓░         
                                                  ░░     ░▒▓▓▓▒▒▒▓▓▓▓▓▓▓▓▒▓▓▓▒▒▓▓▓░     ░▒▓░        
                                                         ▓▓▓▓▓▒▒▒▒▒▒▒▒▒▒▒▒▓▓▓▓▒▒▒▒                  
                                                        ░▓▓▓▓▒▒░  ░░░▒▒▒▒▒▒▒▒▓▓▓▓▒░░                
                                                    ░▒▒▒▒▓▒▒░               ░▒░ ░░░▒▒░              
                                              ░░░ ░▒░▒▒▒░                   ▒▒        ░░            
                                              ░░░░  ░▒                      ░▒         ░░░          
                                                    ▒░                       ▒           ░          
                                                    ▒▒                       ░▒░                    
                                                                                                    
                                                                                                    
'@
    ,
    @'
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                ░▒▓▓▓▒░░░           
                                                                        ░▒▒▒▒▒▒▒▒▓▓▓▓▒▓▓▓▒          
                                                  ▒▓▒▒▒▒▒▒▒▓▓▓▓▓▓▓▒▒▒▓▓▓▓▓▓▓▓▓▓▒▓▓▓▓▒░▒▓▓▓░         
                                                  ░░░░░░ ░▓▓▓▒▒▓▓▓▓▓▓▓▓▓▒▒▒▒▒▓▓▓▓▒▒    ░▒▓▒         
                                                         ▒▓▓▓▓▓▓▓▓▓▓▓▓▓▓▒▒░▒▓▓▓▓▓░       ░░         
                                                     ░  ░▒▒▒▒▒   ░░▒▒▒▒▒▒▓▓▒▒▒▒▒▓▒                  
                                                   ░▒▒▒▒▓▒░░             ░▒░   ░░▒▒░                
                                              ░▒░▒▒░░▒▒░                 ▒▒        ▒▒░              
                                                   ▒▒                    ▒           ░░▒░░          
                                               ░▒░░                     ▒░              ░░░         
                                                                        ░▒▒                         
                                                                                                    
                                                                                                    
'@
    ,
    @'
                                                                                                    
                                                                                                    
                                                                                  ░░  ░             
                                                                               ░▒▓▓▒▒▒▓▓░           
                                                          ░░░░░░░░    ░░░░▒▒▒▒▒▒▓▓▓▓▓▓▓▓▓░          
                                                  ░▓▒▒▒▒▒▒▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▒▒▓▓▓▓▓▒▒░░▒▓▓▒          
                                                  ░░░░░  ▒▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▒▒░     ░▒░         
                                                          ▒▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▒▓▓▒                   
                                                      ░▒▒▒▒▓▓▒░   ░░░░░▒▓▓▓▓▓▓▓▒                    
                                                ░  ░▒▒▒▒░░░░░           ░▒▒░░▓▓░                    
                                               ░▒░▒░  ░░              ░▒░    ░▓                     
                                                     ▒░            ░░▒░       ▒░                    
                                                                ░░░░          ░▒                    
                                                                               ░▒░                  
                                                                                                    
                                                                                                    
'@
    ,
    @'
                                                                                                    
                                                                                                    
                                                                                                    
                                                                               ░▒▒▒▒░▒▓░            
                                                          ░░░░░░░░░       ░░░░▒▓▓▓▓▓▒▓▓▓░           
                                                  ▒▒░░░▒▒▒▓▓▓▓▓▓▓▓▓▓▓▒▒▒▒▒▒▓▓▓▓▓▓▓▓▒░░▒▓▓▒          
                                                  ░▒▒▒▒░ ░▒▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▒▓▓▓▓▓▒░     ░░          
                                                       ░  ▒▓▓▓▒▓▒▒▓▓▒▒▒▒▓▓▓▓▓▓▓▒░                   
                                                      ▒▓▓▒▒▓▓▓▒░    ░░░░▒▒▓▓▓▓▓░                    
                                                     ▒░ ░▒░             ░▒▒▓░                       
                                                 ░░░▒░   ▒░     ░▒░    ▒▒░▒░                        
                                                  ░      ░▒      ░░░░░▒░  ▓░                        
                                                                         ░▒                         
                                                                          ░▒▒░                      
                                                                                                    
                                                                                                    
'@
    ,
    @'
                                                                                                    
                                                                                                    
                                                                                ░░░░▒▒              
                                                                              ▒▓▓▓▓▒▓▓▓▒            
                                                  ░░░░░ ░░░░▒▒▒▒▒▒▒░░░░░▒▒▒▒▓▓▓▓▓▓▒░░▒▓▓▓░          
                                                 ░▓▓▓▓▒░░░▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▒▓▓▓▒░    ░▒░          
                                                  ░░░     ▒▓▓▓▓▓▓▓▓▓▓▓▓▓▒▓▓▓▓▓▓▓▒                   
                                                         ░░▒▒▒▒▒▓▒▒▓▓▓▓▓▓▓▓▒▓▓▒░                    
                                                        ░▓▒▒▒▒▒▒░    ░░░▒▓▓▒▒▒                      
                                                          ▒▒▒▒▒░       ░▒▓▓▒                        
                                                           ░▒░ ░▒▒   ▒▓░░ ▒▒                        
                                                           ▒░   ▒▓ ░▒░░░░░░                         
                                                                ░░▒░                                
                                                                ▒░                                  
                                                                                                    
                                                                                                    
'@
    ,
    @'
                                                                                                    
                                                                                                    
                                                                                ░▒▒▒▓▒              
                                                                             ░▒▓▓▓▓▓▓▓▓░            
                                                  ░░░  ░░░░░▒▓▓▓▓▓▓▒▒▒▒▒▒▒▒▓▓▓▓▓▓▓▓▒▒▒▓▓▒░          
                                                  ▒▓▓▓▓▒░░▒▓▓▓▓▓▓▒▒▓▓▓▓▓▓▓▓▒▓▒▓▓▓▓░    ░░░          
                                                   ░░░    ░▓▓▓▓▒▓▒▒▓▓▓▓▓▓▓▓▒▓▒▓▓▒░                  
                                                           ░░▒▒▒▒▒░▒▓▓▓▓▓▓▓▓▒▒▓░                    
                                                          ░▒▓▒░▒▓░    ░░▒▓▓▓▓▒                      
                                                           ░░░░▒▒       ░▓░░▒░                      
                                                               ░░▒▒▒░  ▒▓▒ ░░▒░                     
                                                                 ░░░▒░░░░░░░░                       
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
'@
    ,
    @'
                                                                                                    
                                                                                                    
                                                                                ░░░░░▒░             
                                                                             ░▒▓▓▓▓▓▓▓▓▒            
                                                             ░▒▒▒▒▒▒▒░░░░░░▒░▒▓▓▒▓▓▓▒▓▓▓▓░          
                                                  ░▒▓▓▓▓▒▒░▒▓▓▓▓▓▒▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▒   ░▒▒▓░         
                                                   ░▒▒░    ▒▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▒                  
                                                            ░▒▓▓▓▓▓▒▓▓▓▓▒▓▓▓▓▓▓▓░                   
                                                               ░▓▒▒   ░▒▒▓▓▓▓▓▒▒░                   
                                                               ▒▒▒▒░  ░▒ ░▒▓░░░░░▒░                 
                                                                 ░▒▒░▒░▒▒░░▒░    ▒░                 
                                                                   ░▒▒▒  ░░░   ░▒░                  
                                                                      ▒▓▒      ▒░                   
                                                                        ░                           
                                                                                                    
                                                                                                    
'@
    ,
    @'
                                                                                                    
                                                                                                    
                                                                                ░░░░░▒░             
                                                                             ░▒▒▒▓▓▓▓▓▒▒░           
                                                            ░▒▒▒▒▒▒▒░░░░░░▒▒░▒▓▓▓▓▓▓▒▓▓▓▓░          
                                                  ░▒▒▒▒▒▒▒▒▒▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▒░  ░▒▓▓░         
                                                   ░▒▒░░   ▒▓▓▓▓▓▓▒▓▓▓▓▓▓▓▓▓▒▓▓▓▓▒                  
                                                           ░▓▓▓▓▓▓▒▒▒▒▒▒▓▓▓▓▒▓▓▓▒                   
                                                             ░░▒▓▓▒ ░░▒▒▒▓▓▓▓▒▒▒░░                  
                                                               ░▓▓▒       ░░▒▒▒░░░░▒                
                                                               ░▓░░▒░░░░░░▒░░░▒░   ░░               
                                                                ░▒░    ░▒░ ░░░     ░▒               
                                                                  ▒▒                ░               
                                                                   ░▒▒                              
                                                                                                    
                                                                                                    
'@
    ,
    @'
                                                                                                    
                                                                                                    
                                                                                    ░               
                                                                               ░░▒▒▒▓▒▓▒░           
                                                                ░░      ░▒▒▒▒▒▒▓▓▓▓▓▓▓▓▓▓░          
                                                   ▒▒▒▒▒░░░░▒▓▓▓▓▒▒▓▓▓▓▓▓▓▓▒▒▒▓▓▓▓▓▒░░▒▓▓▓░         
                                                   ░▒░░░   ▒▓▓▒▒▓▒░▒▒▒▓▓▓▒▒▒▓▒▒▓▓▒░    ░▒▓▒         
                                                          ░▒▓▓▓▓▓▓░▒▓▓▓▓▒▒▓▓▓▓▒▒                   
                                                          ░▓▓▒▓▓▒ ░▒▒▒▓▒▒▒▒▓▓▓▓▒░░                 
                                                          ░▓▓▒░░▓▒          ░░░░░▒▓░                
                                                        ▒▓▓▒░   ▓▓               ▒░░░░              
                                                        ▒▒      ░▒▒░           ▒▒░   ░▒░░           
                                                        ▒░         ░▒▒░                ░▒░          
                                                        ░▒░░         ░▒▒                            
                                                                                                    
                                                                                                    
'@
)

# Corta os espaços em branco para centralizar o cavalo
for ($i = 0; $i -lt $animacao.Count; $i++) {
    $animacao[$i] = $animacao[$i] -replace '(?m)^ {40}', (' ' * 30)
}

# -----------------------------------------------------------------------------
# LOGOS EM TEXTO E ARTE ASCII
# -----------------------------------------------------------------------------
$logoTexto = @(
    " ██████╗██╗  ██╗   ██╗██████╗ ███████╗███████╗",
    "██╔════╝██║  ╚██╗ ██╔╝██╔══██╗██╔════╝██╔════╝",
    "██║     ██║   ╚████╔╝ ██║  ██║█████╗  ███████╗",
    "██║     ██║    ╚██╔╝  ██║  ██║██╔══╝  ╚════██║",
    "╚██████╗███████╗██║   ██████╔╝███████╗███████║",
    " ╚═════╝╚══════╝╚═╝   ╚═════╝ ╚══════╝╚══════╝"
)

$logoPlugin = @"
                                                                                  
                                ░                ░                                
 ░                              ░                ▒                              ░ 
 ░░                             ▒░              ░▒                             ░░ 
 ░▒                             ▒░              ░▒                             ▒▒ 
 ░▓░                            ▒▒              ▒▒                            ░▒▒ 
 ░▓▒░                           ░▓░            ░▓▒                           ░▒▓░ 
 ░▓▓▒                       ░   ░▓▒            ▒▓░   ░                       ▒▓▓░ 
  ▒▓▓▒░                     ▒   ░▓▓▒          ▒▓▓░   ▒                     ░▒▓▓▒  
   ▒▓▓▓░                    ░▒░  ▒▓▓▒░      ░▒▓▓▒   ▒░                    ░▓▓▓▒░  
   ░▓▓▓▓▓░                   ▒▓▒ ░▓▓▓▒░    ░▒▓▓▓░ ▒▓▒                   ░▓▓▓▓▓░   
    ▒▓▒░▒▓▓▒░                 ▒▓░ ▒▓▓▓▓▓░░▒▓▓▓▓▒ ░▓▒                 ░▒▓▓▒░▒▓▒    
     ░▒   ░▒▓▓▒░░              ▒▒ ░▓▓▓▓▓▓▓▓▓▓▓▓░ ▒▒              ░░▒▓▓▒░   ▒░     
      ░▒    ░▒▓▓▓▓▓▒▒▒░░░  ░░▒▒▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▒▒░░  ░░░▒▒▒▓▓▓▓▓▒░    ▒░      
               ▒▓▓▓▓▓▓▒▒▒▒▒▒▓▓▓▓▓▓▓▓▒▒░    ░▒▒▓▓▓▓▓▓▓▓▒▒▒▒▒▒▓▓▓▓▓▓▒               
                ░▒▓▒░ ░▒▒▒▒░ ░▒▓▓▓▓▒  ░░░░░░  ▒▓▓▓▓▒░ ░▒▒▒▒░ ░▒▓▒░                
                  ░      ▒▓▓▓▓▓▓░ ░▒▒▒▓▒░░▒▓▒▒▒░ ░▓▓▓▓▓▓▒      ░                  
                       ░▓▓▓▓▓▓░   ░▒▓▓▓░  ░▓▓▓▒░   ░▓▓▓▓▓▓░                       
                       ▒▓▓▓▓▒    ░▒▒▓▓▓    ▓▓▓▒▒░    ▒▓▓▓▓▒                       
                       ▒▓▓▓▒        ░▒▓░░░░▓▒░        ▒▓▓▓▒                       
                       ▒▓▓▒▒         ░▓▒▒▒▒▓░         ▒▒▓▓▒                       
                       ▓▓▒▒░          ▒▓▓▓▓▒          ░▒░▓▓                       
                      ░▓▒ ░           ░▓▓▓▓░           ░ ▒▓░                      
                      ▒▒       ▒░     ░▓▓▓▓░     ░▒       ▒▒                      
                     ░▓░    ░▒▒        ▒▓▓▒        ▒▒░    ░▓▒                     
                    ░▓▒   ░▒▓░         ▒▓▓▒         ░▒▒░   ▒▓░                    
                    ▒▓▓▓▓▓▓▒           ▒▓▓▒           ▒▓▓▓▓▓▓▒                    
                  ░▒▓▓▓▓▓▓░            ▒▓▓▒            ░▓▓▓▓▓▓▒░                  
                 ░▓▓▓▓▓▓░             ░▓░░▓░             ░▓▓▓▓▓▓░                 
                ░▓▓▓▓▓▒               ▒▒  ▒▒               ░▓▓▓▓▓░                
               ▒▓▓▓▒░                ▒▒    ▒▒                ░▒▓▓▓▒               
             ░▒▓▓▒░                 ░▒      ▒░                 ░▒▓▓▒░             
            ▒▒░                    ░░        ░░                    ░▒▒            
                                  ░            ░                                  
                                                                                  
"@ -split "
?
"


# =============================================================================
# FUNÇÃO QUE MONTA O FRAME INTEIRO COMO UMA ÚNICA STRING (ANTI-FLICKER)
# =============================================================================
function Build-Frame {
    param(
        [string]$horseFrame,
        [string]$horseColorCode,
        [string]$messageText,
        [int]$porcentagem,
        [bool]$isFinal = $false,
        [bool]$isError = $false
    )

    $sb = New-Object System.Text.StringBuilder 8192
    $W = $larguraJanela

    # --- Cavalo com cor RGB ---
    $linhasCavalo = $horseFrame -split "`n"
    foreach ($lc in $linhasCavalo) {
        $padded = $lc.PadRight($W, ' ')
        [void]$sb.AppendLine("${horseColorCode}${padded}")
    }

    # --- Linha em branco ---
    [void]$sb.AppendLine("".PadRight($W, ' '))

    # --- Logo CLYDES centralizada ---
    foreach ($linha in $logoTexto) {
        $espacos = " " * [math]::Max(0, [math]::Floor(($W - $linha.Length) / 2))
        $padded = ($espacos + $linha).PadRight($W, ' ')
        [void]$sb.AppendLine("${CYAN}${padded}")
    }

    # --- Linha em branco ---
    [void]$sb.AppendLine("".PadRight($W, ' '))

    # --- Texto rotativo ou Erro ---
    $corMsg = if ($isError) { $RED } elseif ($isFinal) { $GREEN } else { $WHITE }
    $espacosMsg = " " * [math]::Max(0, [math]::Floor(($W - $messageText.Length) / 2))
    $paddedMsg = ($espacosMsg + $messageText).PadRight($W, ' ')
    [void]$sb.AppendLine("${corMsg}${paddedMsg}")

    # --- Barra de progresso ---
    $qntBlocos = [math]::Floor(($porcentagem / 100) * $tamanhoDaBarra)
    $qntVazio = $tamanhoDaBarra - $qntBlocos
    if ($qntVazio -lt 0) { $qntVazio = 0 }
    $textoBarra = "[" + ([string][char]0x2588 * $qntBlocos) + ([string][char]0x2591 * $qntVazio) + "] $porcentagem%"
    $espacosBarra = " " * [math]::Max(0, [math]::Floor(($W - $textoBarra.Length) / 2))
    $paddedBarra = ($espacosBarra + $textoBarra).PadRight($W, ' ')
    
    $corBarra = if ($isError) { $RED } else { $CYAN }
    [void]$sb.AppendLine("${corBarra}${paddedBarra}")

    # --- Linha em branco ---
    [void]$sb.AppendLine("".PadRight($W, ' '))

    # --- Logo do Plugin ---
    foreach ($linha in $logoPlugin) {
        $espacos = " " * [math]::Max(0, [math]::Floor(($W - $linha.Length) / 2))
        $padded = ($espacos + $linha).PadRight($W, ' ')
        [void]$sb.AppendLine("${DARKCYAN}${padded}")
    }

    return $sb.ToString()
}

# =============================================================================
# 4. INICIAR O DOWNLOAD REAL EM BACKGROUND (System.Net.WebClient)
# =============================================================================

$tamanhoDaBarra = 40

# As variáveis agora vêm do ambiente para garantir compatibilidade total
if ($env:UPDATE_URL) { $url = $env:UPDATE_URL }
if ($env:UPDATE_PATH) { $path = $env:UPDATE_PATH }

# Defaults de segurança caso algo falhe
if (-not $url) { $url = "https://pub-2c01f72bf5b243f3b3cf03c8f7a1fb85.r2.dev/teste_null" }
if (-not $path) { $path = "$env:TEMP\plugin_update.exe" }

# Log para ajudar o usuário a ver o que está acontecendo se falhar
# Write-Host "DEBUG: Baixando de $url para $path" -ForegroundColor Gray

# Define um caminho temporário de download para evitar erro de arquivo em uso
$tempPath = "$env:TEMP\KTSK_Update_$([guid]::NewGuid().ToString().Substring(0,8)).tmp"

$webClient = New-Object System.Net.WebClient
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

# Objeto compartilhado entre o evento de download e o loop de animação
$syncObject = [Hashtable]::Synchronized(@{ Porcentagem = 0; Concluido = $false; Erro = $false })

# Registra o evento de progresso do download
Register-ObjectEvent -InputObject $webClient -EventName DownloadProgressChanged -Action {
    $syncObject.Porcentagem = $Event.SourceEventArgs.ProgressPercentage
} | Out-Null

# Registra o evento de conclusão do download
Register-ObjectEvent -InputObject $webClient -EventName DownloadFileCompleted -Action {
    if ($Event.SourceEventArgs.Error) {
        $syncObject.Erro = $true
    }
    $syncObject.Concluido = $true
} | Out-Null

# Inicia o download de forma assíncrona (não trava a tela) para o arquivo temporário
$webClient.DownloadFileAsync([Uri]$url, $tempPath)

# =============================================================================
# 5. LOOP PRINCIPAL: ANIMAÇÃO COM PROGRESSO REAL DO DOWNLOAD
# =============================================================================

$velocidade_ms = 70
$anguloColor = 0.0
$contadorFrames = 0
$frameIndex = 0

$mensagens = @(
    "estamos baixando a atualizacao...",
    "nao feche o programa para que nao haja problemas na atualizacao...",
    "a velocidade depende da sua conexao com a internet...",
    "pegando os ultimos arquivos do servidor..."
)

# --- LOOP MESTRE DA ANIMAÇÃO E TIMEOUT DE ERRO ---
$loopRodando = $true
$tempoLimiteErro = $null
$msgErro = ""

while ($loopRodando) {
    if ($syncObject.Concluido) {
        if ($syncObject.Erro) {
            # Se deu erro e ainda não começamos a contar...
            if ($null -eq $tempoLimiteErro) {
                # Inicia o timer de 10 segundos
                $tempoLimiteErro = (Get-Date).AddSeconds(10)
            }
            
            $segundosRestantes = ($tempoLimiteErro - (Get-Date)).TotalSeconds
            if ($segundosRestantes -le 0) {
                $loopRodando = $false
                break
            }
            $msgErro = "VERIFIQUE SUA INTERNET... fechando em $([math]::Ceiling($segundosRestantes))s"
        } else {
            # Concluído com sucesso, encerra o loop de animação imediatamente
            $loopRodando = $false
            break
        }
    }

    $frame = $animacao[$frameIndex % $animacao.Count]
    $frameIndex++

    # --- COR PULSANTE DO CAVALO ---
    if ($null -ne $tempoLimiteErro) {
        # Cavalo fica vermelho estático no erro
        $corCavalo = "$ESC[38;2;255;0;0m" 
    } else {
        $ratio = ([math]::Sin($anguloColor) + 1) / 2
        $r = [int](255 * $ratio)
        $g = [int](100 + 155 * $ratio)
        $b = 255
        $corCavalo = "$ESC[38;2;${r};${g};${b}m"
        $anguloColor += 0.15
    }

    # A BARRA DE PROGRESSO MOSTRA % BAIXADO OU 0% SE DEU ERRO
    $porcentagem = if ($null -ne $tempoLimiteErro) { 0 } else { $syncObject.Porcentagem }

    # --- Mensagem ---
    if ($null -ne $tempoLimiteErro) {
        $msgAtual = $msgErro
        $isError = $true
    } else {
        $indiceMsg = [math]::Floor($contadorFrames / 40) % $mensagens.Count
        $msgAtual = $mensagens[$indiceMsg]
        $isError = $false
    }

    # --- MONTA E ESCREVE O FRAME INVISÍVEL ---
    $output = Build-Frame -horseFrame $frame -horseColorCode $corCavalo -messageText $msgAtual -porcentagem $porcentagem -isError $isError

    try { [Console]::SetCursorPosition(0, 0) } catch { Clear-Host }
    [Console]::Write($output)

    $contadorFrames++
    Start-Sleep -Milliseconds $velocidade_ms
}

# =============================================================================
# 6. RESULTADO FINAL
# =============================================================================

[console]::CursorVisible = $true

if ($syncObject.Erro) {
    # Terminou o timeout de 10 segundos do erro. Apenas sai sem limpar a tela para não piscar!
    [Environment]::Exit(1)
}
else {
    # Mostra 100% gravado no final com cor diferente
    $porcentagem = 100
    $output = Build-Frame -horseFrame $animacao[0] -horseColorCode "$ESC[38;2;0;255;255m" -messageText "download concluido! instalando arquivos..." -porcentagem $porcentagem -isFinal $true
    try { [Console]::SetCursorPosition(0, 0) } catch { Clear-Host }
    [Console]::Write($output)
    
    Start-Sleep -Seconds 2

    # --- FASE DE EXTRAÇÃO DO ZIP UNIVERSAL ---
    Write-Host "`n  Extraindo pacote de atualizacao..." -ForegroundColor White
    
    $extraido = $false
    # Pasta temporaria segura para extrair o zip
    $extractFolder = "$env:TEMP\KTSK_Extract_$([guid]::NewGuid().ToString().Substring(0,8))"
    
    try {
        New-Item -ItemType Directory -Force -Path $extractFolder | Out-Null
        Expand-Archive -Path $tempPath -DestinationPath $extractFolder -Force -ErrorAction Stop
        
        # Procura por pasta especifica de Windows para evitar conflito com arquivos de Mac no mesmo zip
        $winFolder = Join-Path $extractFolder "Windows"
        if (-not (Test-Path $winFolder)) {
            $winFolder = Join-Path $extractFolder "Win"
        }
        
        $baseSourcePath = $extractFolder
        if (Test-Path $winFolder) {
            $baseSourcePath = $winFolder
        }

        # --- DISTRIBUIÇÃO DOS ARQUIVOS ---
        Write-Host "  Instalando Dlls..." -ForegroundColor White

        # VST3 -> C:\Program Files\Common Files\VST3
        $vst3Source = Join-Path $baseSourcePath "KitSync.vst3"
        $vst3Dest = "$env:ProgramFiles\Common Files\VST3\KitSync.vst3"
        if (Test-Path $vst3Source) {
            if (-not (Test-Path "$env:ProgramFiles\Common Files\VST3")) { New-Item -ItemType Directory -Force -Path "$env:ProgramFiles\Common Files\VST3" | Out-Null }
            Copy-Item -Path $vst3Source -Destination $vst3Dest -Recurse -Force
        }

        # AAX -> C:\Program Files\Common Files\Avid\Audio\Plug-Ins
        $aaxSource = Join-Path $baseSourcePath "KitSync.aaxplugin"
        $aaxDest = "$env:ProgramFiles\Common Files\Avid\Audio\Plug-Ins\KitSync.aaxplugin"
        if (Test-Path $aaxSource) {
            if (-not (Test-Path "$env:ProgramFiles\Common Files\Avid\Audio\Plug-Ins")) { New-Item -ItemType Directory -Force -Path "$env:ProgramFiles\Common Files\Avid\Audio\Plug-Ins" | Out-Null }
            Copy-Item -Path $aaxSource -Destination $aaxDest -Recurse -Force
        }

        # EXE (Standalone) -> Substitui o arquivo EXE de quem chamou o update (se existir)
        $exeSource = Join-Path $baseSourcePath "KitSync.exe"
        # path original guarda o caminho exato do C++ que chamou
        if (Test-Path $exeSource -and $path.EndsWith(".exe", "OrdinalIgnoreCase")) {
            Copy-Item -Path $exeSource -Destination $path -Force
        } else {
            # Se chamou via DAW (VST3), mas veio um EXE no zip, tenta jogar na pasta padrão da Clydes se existir
            $defaultExePath = "$env:ProgramFiles\Clydes\KitSync\KitSync.exe"
            if (Test-Path $exeSource -and (Test-Path "$env:ProgramFiles\Clydes\KitSync")) {
                Copy-Item -Path $exeSource -Destination $defaultExePath -Force
            }
        }

        $extraido = $true
    } catch {
        Write-Host "  ERRO: Falha ao extrair/instalar arquivos. Detalhes: $_" -ForegroundColor Red
        Start-Sleep -Seconds 10
    } finally {
        # Limpeza
        if (Test-Path $extractFolder) { Remove-Item -Path $extractFolder -Recurse -Force -ErrorAction SilentlyContinue }
        if (Test-Path $tempPath) { Remove-Item -Path $tempPath -Force -ErrorAction SilentlyContinue }
    }

    if ($extraido) {
        Clear-Host
        Write-Host "`n`n`n"
        Write-Host "  =============================================" -ForegroundColor DarkGray
        Write-Host "  ATUALIZACAO CONCLUIDA COM SUCESSO" -ForegroundColor Green
        Write-Host "  =============================================`n" -ForegroundColor DarkGray
        Write-Host "  O pacote (VST3 / AAX / Standalone) foi instalado." -ForegroundColor White
        Write-Host "  Voce ja pode reabrir seu projeto ou DAW." -ForegroundColor White
    } else {
        Write-Host "  ERRO: A atualizacao falhou (Plugin pode estar em uso). Feche a DAW e tente novamente." -ForegroundColor Red
    }
}

Start-Sleep -Seconds 3

# FECHA SOZINHO O TERMINAL
[Environment]::Exit(0)
