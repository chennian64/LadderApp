using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class FontTreeTableViewEditor : ITreeTableViewEditor
{
	private static FontTreeTableViewEditor s_fontEditor = new FontTreeTableViewEditor();

	public static ITreeTableViewEditor FontEditor => s_fontEditor;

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
		button.Click += OnFontButtonClick;
		bounds.Width -= num;
		textBox.AutoSize = false;
		textBox.BackColor = view.BackColor;
		textBox.BorderStyle = BorderStyle.FixedSingle;
		textBox.Size = new Size(bounds.Width, bounds.Height);
		textBox.Location = Point.Empty;
		textBox.Font = view.Font;
		textBox.ForeColor = view.ForeColor;
		textBox.Text = ((cImmediate == '\0') ? ConvertToString(obj) : cImmediate.ToString());
		textBox.TextAlign = textAlign;
		textBox.Tag = obj?.GetType();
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

	protected virtual object ConvertFromString(string stText, Type type)
	{
		if (stText != null)
		{
			TypeConverter converter = TypeDescriptor.GetConverter(type);
			if (converter != null && converter.CanConvertFrom(typeof(string)))
			{
				return converter.ConvertFromString(stText);
			}
		}
		return null;
	}

	protected virtual string ConvertToString(object value)
	{
		if (value != null)
		{
			TypeConverter converter = TypeDescriptor.GetConverter(value);
			if (converter != null && converter.CanConvertTo(typeof(string)))
			{
				return converter.ConvertToString(value);
			}
		}
		return null;
	}

	public bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		return false;
	}

	private void OnFontButtonClick(object sender, EventArgs e)
	{
		FontDialog fontDialog = new FontDialog
		{
			ShowColor = true,
			ShowEffects = true
		};
		if ((sender as Button).Tag is NodeIndexCellData nodeIndexCellData)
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
			fontDialog.Font = (Font)nodeIndexCellData.Node.CellValues[nodeIndexCellData.ColumnIndex];
			nodeIndexCellData.Node.EndEdit(nodeIndexCellData.ColumnIndex, bCancel: true);
			if (fontDialog.ShowDialog(view) == DialogResult.OK)
			{
				modelNode.SetValue(nodeIndexCellData.ColumnIndex, fontDialog.Font);
			}
		}
	}
}
