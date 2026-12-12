using System;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Reflection;
using System.Security.Cryptography;
using System.Threading;
using System.Windows.Forms;

static class CameraBridgeLauncher
{
    [STAThread]
    static void Main(string[] args)
    {
        try
        {
            var assembly = Assembly.GetExecutingAssembly();
            var launcher = assembly.Location;
            var project = new DirectoryInfo(Path.GetDirectoryName(launcher));
            while (project != null && !File.Exists(Path.Combine(project.FullName, "models", "catalog", "MODEL_CATALOG.json")))
                project = project.Parent;
            var root = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "TOTET", "Camera Bridge");
            using (var archive = assembly.GetManifestResourceStream("camera_bridge.zip"))
            using (var sha = SHA256.Create())
            using (var guard = new Mutex(false, @"Local\TOTET.CameraBridgeInstall"))
            {
                var build = BitConverter.ToString(sha.ComputeHash(archive)).Replace("-", "").Substring(0, 16);
                var files = Path.Combine(root, "bundle-" + build);
                try { guard.WaitOne(); }
                catch (AbandonedMutexException) { }
                try
                {
                    if (!File.Exists(Path.Combine(files, ".ready")))
                    {
                        archive.Position = 0;
                        using (var zip = new ZipArchive(archive, ZipArchiveMode.Read))
                        {
                            Directory.CreateDirectory(files);
                            foreach (var entry in zip.Entries)
                                entry.ExtractToFile(Path.Combine(files, entry.Name), true);
                        }
                        File.WriteAllText(Path.Combine(files, ".ready"), build);
                    }
                }
                finally { guard.ReleaseMutex(); }

                var python = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                                          "Programs", "Python", "Python312", "pythonw.exe");
                var arguments = "\"" + Path.Combine(files, "one_click_camera.py") + "\" --launcher \"" + launcher + "\"";
                if (project != null) arguments += " --project \"" + project.FullName + "\"";
                if (Array.IndexOf(args, "--tray") >= 0) arguments += " --tray";
                if (!File.Exists(python))
                {
                    python = "pyw.exe";
                    arguments = "-3.12 " + arguments;
                }
                Process.Start(new ProcessStartInfo(python, arguments) { UseShellExecute = false, CreateNoWindow = true });
            }
        }
        catch (Exception error)
        {
            MessageBox.Show(error.Message, "TOTET Camera Bridge", MessageBoxButtons.OK, MessageBoxIcon.Error);
        }
    }
}
