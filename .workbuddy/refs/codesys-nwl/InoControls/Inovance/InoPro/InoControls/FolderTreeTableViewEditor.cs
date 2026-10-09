using System;
using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class FolderTreeTableViewEditor : ITreeTableViewEditor
{
	private bool _bAllowNewFolder;

	private string _stDescription;

	public FolderTreeTableViewEditor(string stDescription, bool bAllowNewFolder)
	{
		if (stDescription == null)
		{
			throw new ArgumentNullException("stDescription");
		}
		_stDescription = stDescription;
		_bAllowNewFolder = bAllowNewFolder;
	}

	public object AcceptEdit(TreeTableViewNode node, Control control)
	{
		return control.Controls[0].Text;
	}

	public Control BeginEdit(TreeTableViewNode node, int nModelColumnIndex, char cImmediate, ref bool bEditComplete)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		TreeTableView view = node.View;
		if (view == null)
		{
			throw new ArgumentException("The node is not associated with a view.");
		}
		Panel panel = new Panel
		{
			Bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.Editable)
		};
		Button button = new Button
		{
			FlatStyle = FlatStyle.System,
			Text = "...",
			Size = new Size((int)view.Font.SizeInPoints * 3, panel.Height),
			Font = view.Font,
			Tag = new NodeIndexCellData(node, nModelColumnIndex)
		};
		button.Location = new Point(panel.Width - button.Width, 0);
		button.Click += OnButtonClick;
		TextBox textBox = new TextBox
		{
			AutoSize = false,
			BackColor = view.BackColor,
			BorderStyle = BorderStyle.FixedSingle,
			Size = new Size(panel.Width - button.Width, panel.Height),
			Location = Point.Empty,
			Font = view.Font,
			ForeColor = view.ForeColor,
			Text = node.CellValues[nModelColumnIndex].ToString(),
			TextAlign = view.Columns2[nModelColumnIndex].TextAlign,
			Tag = node.CellValues[nModelColumnIndex]
		};
		if (cImmediate == '\0')
		{
			textBox.SelectAll();
		}
		else
		{
			textBox.Select(1, 0);
		}
		panel.Controls.Add(textBox);
		panel.Controls.Add(button);
		return panel;
	}

	private void OnButtonClick(object sender, EventArgs e)
	{
		if (((Button)sender).Tag is NodeIndexCellData nodeIndexCellData)
		{
			TreeTableView view = nodeIndexCellData.Node.View;
			if (view == null)
			{
				throw new ArgumentException("The node is not associated with a view.");
			}
			ITreeTableNode modelNode = view.GetModelNode(nodeIndexCellData.Node);
			if (modelNode == null)
			{
				throw new ArgumentException("The node is not associated to a model node.");
			}
			FolderBrowserDialog folderBrowserDialog = new FolderBrowserDialog
			{
				SelectedPath = nodeIndexCellData.Node.CellValues[nodeIndexCellData.ColumnIndex].ToString(),
				Description = _stDescription,
				ShowNewFolderButton = _bAllowNewFolder
			};
			nodeIndexCellData.Node.EndEdit(nodeIndexCellData.ColumnIndex, bCancel: true);
			if (folderBrowserDialog.ShowDialog(view) == DialogResult.OK)
			{
				modelNode.SetValue(nodeIndexCellData.ColumnIndex, folderBrowserDialog.SelectedPath);
			}
		}
	}

	public bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		return false;
	}
}
