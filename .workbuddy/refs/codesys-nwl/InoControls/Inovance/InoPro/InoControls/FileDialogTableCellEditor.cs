using System;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class FileDialogTableCellEditor : DialogTableCellEditor
{
	private FileDialog _fileDialog;

	public FileDialogTableCellEditor(FileDialog fileDialog)
	{
		if (fileDialog == null)
		{
			throw new ArgumentNullException("fileDialog");
		}
		_fileDialog = fileDialog;
	}

	protected override void HandleButtonClick(TextBoxWithButton control)
	{
		_fileDialog.FileName = control.TextBox.Text;
		if (_fileDialog.ShowDialog(control) == DialogResult.OK)
		{
			control.TextBox.Text = _fileDialog.FileName;
			control.TextBox.SelectAll();
			control.TextBox.Focus();
		}
	}
}
