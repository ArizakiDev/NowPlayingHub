using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;

namespace NowPlayingHub;

public partial class FirmwareView : UserControl
{
    public FirmwareView() { InitializeComponent(); }

    static string? DroppedFile(DragEventArgs e) =>
        e.Data.GetData(DataFormats.FileDrop) is string[] { Length: 1 } f ? f[0] : null;

    void File_DragOver(object sender, DragEventArgs e)
    {
        e.Effects = DroppedFile(e) != null ? DragDropEffects.Copy : DragDropEffects.None;
        e.Handled = true;
    }

    void File_Drop(object sender, DragEventArgs e)
    {
        e.Handled = true;
        if (DroppedFile(e) is not { } path || DataContext is not FirmwareViewModel vm) return;
        // Après le retour à l'Explorateur, sinon la question le bloquerait.
        Dispatcher.BeginInvoke(new Action(async () => await vm.InstallFileAsync(path)));
    }
}
