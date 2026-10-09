using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class ColorFontTreeTableViewEditor : ITreeTableViewEditor
{
	private static ColorFontTreeTableViewEditor s_fontEditor = new ColorFontTreeTableViewEditor();

	public static ITreeTableViewEditor ColorFontEditor => s_fontEditor;

	public object AcceptEdit(TreeTableViewNode node, Control control)
	{
		if (control.Controls.Count > 0 && control.Controls[0] is TextBox textBox)
		{
			ColorFont colorFont = (ColorFont)textBox.Tag;
			colorFont.Font = (Font)ConvertFromString(textBox.Text, colorFont.Font.GetType());
			return colorFont;
		}
		return null;
	}

	public Control BeginEdit(TreeTableViewNode node, int nColumnIndex, char cImmediate, ref bool bEditComplete)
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
		NodeIndexCellData tag = new NodeIndexCellData(node, nColumnIndex);
		ColorFont colorFont = (ColorFont)node.CellValues[nColumnIndex];
		HorizontalAlignment textAlign = view.Columns[nColumnIndex].TextAlign;
		Rectangle bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.Editable);
		TextBox textBox = new TextBox();
		Button button = new Button();
		Panel obj = new Panel
		{
			Bounds = bounds
		};
		string text = "...";
		int num = (int)(view.Font.SizeInPoints * 3f);
		button.FlatStyle = FlatStyle.Standard;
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
		textBox.Text = ((cImmediate == '\0') ? ConvertToString(colorFont.Font) : cImmediate.ToString());
		textBox.TextAlign = textAlign;
		textBox.Tag = colorFont;
		if (cImmediate == '\0')
		{
			textBox.SelectAll();
		}
		else
		{
			textBox.Select(1, 0);
		}
		obj.Controls.Add(textBox);
		obj.Controls.Add(button);
		return obj;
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
			ColorFont colorFont = (ColorFont)nodeIndexCellData.Node.CellValues[nodeIndexCellData.ColumnIndex];
			fontDialog.Font = colorFont.Font;
			fontDialog.Color = colorFont.Color;
			nodeIndexCellData.Node.EndEdit(nodeIndexCellData.ColumnIndex, bCancel: true);
			if (fontDialog.ShowDialog(view) == DialogResult.OK)
			{
				colorFont.Font = fontDialog.Font;
				colorFont.Color = fontDialog.Color;
				modelNode.SetValue(nodeIndexCellData.ColumnIndex, colorFont);
			}
		}
	}
}
