using System;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;
using System.Threading;
using System.Windows.Forms;

internal static class LocalServerLauncher
{
    private static readonly string Root = AppDomain.CurrentDomain.BaseDirectory;

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetPrivateProfileInt(string section, string key, int fallback, string filename);

    private static Process OpenConsole(string folder)
    {
        string directory = Path.Combine(Root, folder);
        string exe = Path.Combine(directory, "Server.exe");
        foreach (Process candidate in Process.GetProcessesByName("Server"))
        {
            try
            {
                if (String.Equals(candidate.MainModule.FileName, exe, StringComparison.OrdinalIgnoreCase))
                    return candidate;
            }
            catch (InvalidOperationException) { } // A server exited during enumeration.
            candidate.Dispose();
        }
        return Process.Start(new ProcessStartInfo(exe) { WorkingDirectory = directory });
    }

    private static void WaitForLogin(Process login)
    {
        string config = Path.Combine(Root, "game-server", "server.ini");
        int port = GetPrivateProfileInt("LoginServer", "Port", 0, config);
        if (port < 1 || port > 65535) throw new InvalidDataException("Invalid login server port in " + config);
        var listener = new Regex(@"^\s*TCP\s+\S+:" + port + @"\s+\S+:0\s+\S+\s+" + login.Id + @"\s*$",
                                 RegexOptions.Multiline);
        var command = new ProcessStartInfo(Path.Combine(Environment.SystemDirectory, "netstat.exe"), "-ano -p TCP")
        {
            UseShellExecute = false, RedirectStandardOutput = true, CreateNoWindow = true
        };
        var elapsed = Stopwatch.StartNew();
        do
        {
            if (login.HasExited) throw new InvalidOperationException("The login server exited. See login-server\\Log.txt.");
            using (Process netstat = Process.Start(command))
            {
                string output = netstat.StandardOutput.ReadToEnd();
                netstat.WaitForExit();
                if (netstat.ExitCode != 0) throw new InvalidOperationException("Could not read the local TCP listeners.");
                if (listener.IsMatch(output)) return;
            }
            Thread.Sleep(400);
        } while (elapsed.Elapsed < TimeSpan.FromSeconds(90));
        throw new TimeoutException("The login server did not open port " + port + ". See login-server\\Log.txt.");
    }

    [STAThread]
    private static int Main(string[] args)
    {
        try
        {
            if (args.Length != 1 || (args[0] != "Login" && args[0] != "Game"))
                throw new ArgumentException("Use the Start Login Server or Start Game Server shortcut.");
            string name = @"Local\PristonServerStartup_" + Regex.Replace(Root.ToUpperInvariant(), @"\W", "_");
            using (var gate = new Mutex(false, name))
            {
                try
                {
                    if (!gate.WaitOne(TimeSpan.FromMinutes(2))) throw new TimeoutException("Another server startup is still in progress.");
                }
                catch (AbandonedMutexException) { } // This thread now owns the mutex.
                try
                {
                    using (Process login = OpenConsole("login-server"))
                    {
                        if (args[0] == "Game")
                        {
                            WaitForLogin(login);
                            using (OpenConsole("game-server")) { }
                        }
                    }
                }
                finally { gate.ReleaseMutex(); }
            }
            return 0;
        }
        catch (Exception e)
        {
            MessageBox.Show(e.Message, "Priston Tale server startup", MessageBoxButtons.OK, MessageBoxIcon.Error);
            return 1;
        }
    }
}
