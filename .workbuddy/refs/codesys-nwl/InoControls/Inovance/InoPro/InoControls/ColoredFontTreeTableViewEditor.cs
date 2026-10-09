using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class ColoredFontTreeTableViewEditor : ITreeTableViewEditor
{
	private bool _bShowColor;

	public ColoredFontTreeTableViewEditor()
	{
		_bShowColor = true;
	}

	public ColoredFontTreeTableViewEditor(bool bShowColor)
	{
		_bShowColor = true;
		_bShowColor = bShowColor;
	}

	public object AcceptEdit(TreeTableViewNode node, Control control)
	{
		if (0 < control.Controls.Count && control.Controls[0] is TextBox textBox)
		{
			ColorFont colorFont = (ColorFont)textBox.Tag;
			if (colorFont.Font != null)
			{
				ColorFont colorFont2 = new ColorFont(Color.Black, null);
				Font font = (Font)ConvertFromString(textBox.Text, colorFont.Font.GetType());
				if (font == null)
				{
					return null;
				}
				colorFont2.Font = AssureFontInPixels(font);
				colorFont2.Color = colorFont.Color;
				return colorFont2;
			}
		}
		return null;
	}

	private Font AssureFontInPixels(Font font)
	{
		if (font.Unit == GraphicsUnit.Point)
		{
			return new Font(font.Name, font.SizeInPoints * 4f / 3f, font.Style, GraphicsUnit.Pixel);
		}
		return font;
	}

	public Control BeginEdit(TreeTableViewNode node, int nModelColumnIndex, char cImmediate, ref bool bEditComplete)
	{
		Panel panel = new Panel();
		if (node != null)
		{
			TreeTableView view = node.View;
			if (view == null)
			{
				return panel;
			}
			NodeIndexCellData tag = new NodeIndexCellData(node, nModelColumnIndex);
			ColorFont colorFont = (ColorFont)node.CellValues[nModelColumnIndex];
			HorizontalAlignment textAlign = view.Columns2[nModelColumnIndex].TextAlign;
			Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.Editable);
			TextBox textBox = new TextBox();
			Button button = new Button();
			panel.Bounds = bounds;
			if (colorFont.Font != null)
			{
				colorFont.Font = new Font(colorFont.Font.Name, colorFont.Font.SizeInPoints, colorFont.Font.Style, GraphicsUnit.Point);
			}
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
			if (cImmediate == '\0')
			{
				if (colorFont.Font == null)
				{
					textBox.Text = string.Empty;
				}
				else
				{
					textBox.Text = ConvertToString(colorFont.Font);
				}
			}
			else
			{
				textBox.Text = cImmediate.ToString();
			}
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
			panel.Controls.Add(textBox);
			panel.Controls.Add(button);
		}
		return panel;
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
			ShowColor = _bShowColor,
			ShowEffects = true
		};
		if (!((sender as Button).Tag is NodeIndexCellData nodeIndexCellData))
		{
			return;
		}
		TreeTableView view = nodeIndexCellData.Node.View;
		if (view == null)
		{
			return;
		}
		ITreeTableNode modelNode = view.GetModelNode(nodeIndexCellData.Node);
		if (modelNode != null)
		{
			ColorFont colorFont = (ColorFont)nodeIndexCellData.Node.CellValues[nodeIndexCellData.ColumnIndex];
			if (colorFont == null)
			{
				fontDialog.Color = Color.Black;
			}
			else
			{
				fontDialog.Font = colorFont.Font;
				fontDialog.Color = colorFont.Color;
			}
			nodeIndexCellData.Node.EndEdit(nodeIndexCellData.ColumnIndex, bCancel: true);
			if (DialogResult.OK == fontDialog.ShowDialog(view))
			{
				ColorFont value = new ColorFont(Color.Black, null)
				{
					Font = AssureFontInPixels(fontDialog.Font),
					Color = fontDialog.Color
				};
				modelNode.SetValue(nodeIndexCellData.ColumnIndex, value);
			}
		}
	}
}
