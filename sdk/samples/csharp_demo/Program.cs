using System;
using System.Linq;
using System.Windows.Forms;

namespace LadderApp.CSharpDemo;

internal static class Program
{
    [STAThread]
    private static int Main(string[] args)
    {
        ApplicationConfiguration.Initialize();
        if (args.Contains("--smoke"))
        {
            using var form = new MainForm();
            bool ok = form.RunSmoke();
            Console.WriteLine($"LadderApp.CSharpDemo --smoke: {(ok ? "PASSED" : "FAILED")}");
            return ok ? 0 : 1;
        }

        Application.Run(new MainForm());
        return 0;
    }
}
