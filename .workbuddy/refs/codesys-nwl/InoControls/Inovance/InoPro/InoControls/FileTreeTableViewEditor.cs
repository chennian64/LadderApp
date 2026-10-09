using System;
using System.Drawing;
using System.Windows.Forms;
using Inovance.InoPro.InoControls.Common;

namespace Inovance.InoPro.InoControls;

public class FileTreeTableViewEditor : ITreeTableViewEditor
{
	private string _filter;

	private Guid _gdStateGuid;

	private string _title;

	public FileTreeTableViewEditor(string filter, string title)
	{
		_filter = string.Empty;
		_title = string.Empty;
		_gdStateGuid = Guid.Empty;
		_filter = filter;
		_title = title;
	}

	public FileTreeTableViewEditor(string stFilter, string stTitle, Guid gdState)
		: this(stFilter, stTitle)
	{
		_gdStateGuid = gdState;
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
		NodeIndexCellData tag = new NodeIndexCellData(node, nModelColumnIndex);
		object obj = node.CellValues[nModelColumnIndex];
		HorizontalAlignment textAlign = view.Columns2[nModelColumnIndex].TextAlign;
		Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.Editable);
		TextBox textBox = new TextBox();
		Button button = new Button();
		Panel obj2 = new Panel
		{
			Bounds = bounds
		};
		string text = "...";
		int num = (int)(view.Font.SizeInPoints * 3f);
		button.FlatStyle = FlatStyle.System;
		button.Text = text;
		button.Size = new Size(num, bounds.Height);
		button.Location = new Point(bounds.Width - num, 0);
		button.Font = view.Font;
		button.Tag = tag;
		button.Click += OnFileButtonClick;
		bounds.Width -= num;
		textBox.AutoSize = false;
		textBox.BackColor = view.BackColor;
		textBox.BorderStyle = BorderStyle.FixedSingle;
		textBox.Size = new Size(bounds.Width, bounds.Height);
		textBox.Location = Point.Empty;
		textBox.Font = view.Font;
		textBox.ForeColor = view.ForeColor;
		textBox.Text = obj.ToString();
		textBox.TextAlign = textAlign;
		textBox.Tag = obj;
		if (cImmediate == '\0')
		{
			textBox.SelectAll();
		}
		else
		{
			textBox.Select(1, 0);
		}
		obj2.Controls.Add(textBox);
		obj2.Controls.Add(button);
		return obj2;
	}

	public bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		return false;
	}

	private void OnFileButtonClick(object sender, EventArgs e)
	{
		if ((sender as Button).Tag is NodeIndexCellData nodeIndexCellData)
		{
			OpenFileDialog openFileDialog = new OpenFileDialog
			{
				Filter = _filter,
				Title = _title
			};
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
			openFileDialog.FileName = nodeIndexCellData.Node.CellValues[nodeIndexCellData.ColumnIndex].ToString();
			nodeIndexCellData.Node.EndEdit(nodeIndexCellData.ColumnIndex, bCancel: true);
			if (_gdStateGuid != Guid.Empty)
			{
				FileDialogHelper.RestoreState(openFileDialog, _gdStateGuid);
			}
			if (openFileDialog.ShowDialog(view) == DialogResult.OK)
			{
				FileDialogHelper.StoreState(openFileDialog, _gdStateGuid);
				modelNode.SetValue(nodeIndexCellData.ColumnIndex, openFileDialog.FileName);
			}
		}
	}
}
