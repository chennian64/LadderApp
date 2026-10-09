using System;
using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class ColorAndAlphaTreeTableViewEditor : ColorTreeTableViewEditor
{
	private static ColorAndAlphaTreeTableViewEditor s_colorEditor = new ColorAndAlphaTreeTableViewEditor();

	public new static ITreeTableViewEditor ColorEditor => s_colorEditor;

	public ColorAndAlphaTreeTableViewEditor()
	{
	}

	public ColorAndAlphaTreeTableViewEditor(bool bAllowAdditionalColors)
		: base(bAllowAdditionalColors)
	{
	}

	public ColorAndAlphaTreeTableViewEditor(bool bAllowAdditionalColors, bool bAllowEmptyColor)
		: base(bAllowAdditionalColors, bAllowEmptyColor)
	{
	}

	public ColorAndAlphaTreeTableViewEditor(object[][] namedColors, bool bAllowAdditionalColors)
		: base(namedColors, bAllowAdditionalColors)
	{
	}

	public ColorAndAlphaTreeTableViewEditor(bool bAllowAdditionalColors, bool bAllowEmptyColor, bool bUseColorDialogImmediately)
		: base(bAllowAdditionalColors, bAllowEmptyColor, bUseColorDialogImmediately)
	{
	}

	public override object AcceptEdit(TreeTableViewNode node, Control control)
	{
		if (base.UseColorDialogImmediately)
		{
			return null;
		}
		int alpha = 255;
		if (control.Controls.Count > 1 && control.Controls[1] is ColorAlphaControl colorAlphaControl)
		{
			alpha = colorAlphaControl.Value;
		}
		if (!(control.Controls[0] is ColorPicker colorPicker))
		{
			return null;
		}
		if (base.NamedColors != null)
		{
			object[] selectedNamedColor = colorPicker.SelectedNamedColor;
			if (selectedNamedColor != null)
			{
				return NamedColorHelper.CreateNamedColor(Color.FromArgb(alpha, colorPicker.Color), (string)selectedNamedColor[1], (string)selectedNamedColor[2]);
			}
			return null;
		}
		return Color.FromArgb(alpha, colorPicker.Color);
	}

	public override Control BeginEdit(TreeTableViewNode node, int nModelColumnIndex, char cImmediate, ref bool bEditComplete)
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
		NodeIndexCellData nodeIndexCellData = new NodeIndexCellData(node, nModelColumnIndex);
		if (base.UseColorDialogImmediately)
		{
			ColorDialog colorDialog = new ColorDialog();
			if (base.CustomColors != null)
			{
				colorDialog.CustomColors = base.CustomColors;
			}
			ITreeTableNode modelNode = view.GetModelNode(nodeIndexCellData.Node);
			if (modelNode == null)
			{
				throw new ArgumentException("The node is not associated to a model node.");
			}
			if (nodeIndexCellData.Node.CellValues[nodeIndexCellData.ColumnIndex] is Color)
			{
				colorDialog.Color = (Color)nodeIndexCellData.Node.CellValues[nodeIndexCellData.ColumnIndex];
			}
			else if (NamedColorHelper.IsNamedColor(nodeIndexCellData.Node.CellValues[nodeIndexCellData.ColumnIndex]))
			{
				colorDialog.Color = NamedColorHelper.GetColor((object[])nodeIndexCellData.Node.CellValues[nodeIndexCellData.ColumnIndex]);
			}
			nodeIndexCellData.Node.EndEdit(nodeIndexCellData.ColumnIndex, bCancel: true);
			base.CustomColors = colorDialog.CustomColors;
			if (modelNode is IPropertyNode5)
			{
				((IPropertyNode5)modelNode).OnDialogClosed();
			}
			if (colorDialog.ShowDialog(view) == DialogResult.OK)
			{
				modelNode.SetValue(nodeIndexCellData.ColumnIndex, colorDialog.Color);
			}
			return null;
		}
		_ = view.Columns2[nModelColumnIndex].TextAlign;
		Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.Editable);
		Rectangle rectangle = bounds;
		Panel panel = new Panel();
		ColorPicker colorPicker = ((base.NamedColors != null) ? new ColorPicker(base.NamedColors, base.AllowAdditionalColors) : ((base.Colors != null) ? new ColorPicker(base.Colors) : ((!base.AllowEmptyColor) ? new ColorPicker() : new ColorPicker(bAllowAdditionalColors: true, base.AllowEmptyColor))));
		int num = (int)(view.Font.SizeInPoints * 3f);
		int num2 = bounds.Width / 2;
		bounds.Height += 2;
		panel.Bounds = bounds;
		Button button = null;
		if (base.Colors == null)
		{
			button = new Button();
			string text = "...";
			button.FlatStyle = FlatStyle.System;
			button.Text = text;
			button.Size = new Size(num, bounds.Height);
			button.Location = new Point(bounds.Width - num - num2, 0);
			button.Font = view.Font;
			button.Tag = nodeIndexCellData;
			button.Click += base.OnButtonClick;
			bounds.Width = bounds.Width - num - num2;
		}
		bounds.Location = Point.Empty;
		colorPicker.Bounds = bounds;
		object obj = node.CellValues[nModelColumnIndex];
		Color color = default(Color);
		if (obj is Color)
		{
			Color color2 = default(Color);
			Color color3 = (Color)obj;
			color = color3;
			color2 = Color.FromArgb(color3.R, color3.G, color3.B);
			colorPicker.Color = color2;
		}
		else if (NamedColorHelper.IsNamedColor(obj))
		{
			colorPicker.SelectedNamedColor = (object[])obj;
			color = colorPicker.Color;
		}
		ColorAlphaControl colorAlphaControl = new ColorAlphaControl();
		rectangle = new Rectangle(new Point(rectangle.Width - num2, 0), new Size(num2, bounds.Height));
		colorAlphaControl.Initialize(rectangle, Convert.ToInt32(color.A), colorPicker.Color);
		colorPicker.Tag = obj?.GetType();
		panel.Controls.Add(colorPicker);
		panel.Controls.Add(colorAlphaControl);
		if (base.Colors == null)
		{
			panel.Controls.Add(button);
		}
		return panel;
	}

	public override bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		return false;
	}
}
