using System.Globalization;
using System.Text;
using System.Windows.Forms;
using Gexter;
using GtaImg;

namespace GxtEditor;

internal static class Program
{
    [STAThread]
    private static void Main()
    {
        ApplicationConfiguration.Initialize();
        Application.Run(new EditorForm());
    }
}

