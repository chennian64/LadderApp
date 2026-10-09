using System;
using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class ColorTreeTableViewEditor : ITreeTableViewEditor
{
	private bool _bAllowAdditionalColors;

	private bool _bAllowEmptyColor;

	private bool _bUseColorDialogImmediately;

	private object[][] _namedColors;

	private static ColorTreeTableViewEditor s_colorEditor = new ColorTreeTableViewEditor();

	private static Color[] s_colors = null;

	private static int[] s_CustomColors = null;

	internal bool AllowAdditionalColors => _bAllowAdditionalColors;

	internal bool AllowEmptyColor => _bAllowEmptyColor;

	public static ITreeTableViewEditor ColorEditor => s_colorEditor;

	public Color[] Colors
	{
		get
		{
			return s_colors;
		}
		set
		{
			s_colors = value;
			_bUseColorDialogImmediately = false;
		}
	}

	public int[] CustomColors
	{
		get
		{
			return s_CustomColors;
		}
		set
		{
			s_CustomColors = value;
		}
	}

	internal object[][] NamedColors => _namedColors;

	internal bool UseColorDialogImmediately => _bUseColorDialogImmediately;

	public ColorTreeTableViewEditor()
	{
		_bAllowAdditionalColors = true;
	}

	public ColorTreeTableViewEditor(bool bAllowAdditionalColors)
	{
		_bAllowAdditionalColors = true;
		_bAllowAdditionalColors = bAllowAdditionalColors;
	}

	public ColorTreeTableViewEditor(bool bAllowAdditionalColors, bool bAllowEmptyColor)
	{
		_bAllowAdditionalColors = true;
		_bAllowAdditionalColors = bAllowAdditionalColors;
		_bAllowEmptyColor = bAllowEmptyColor;
	}

	public ColorTreeTableViewEditor(object[][] namedColors, bool bAllowAdditionalColors)
	{
		_bAllowAdditionalColors = true;
		_namedColors = namedColors;
		_bAllowAdditionalColors = bAllowAdditionalColors;
	}

	public ColorTreeTableViewEditor(bool bAllowAdditionalColors, bool bAllowEmptyColor, bool bUseColorDialogImmediately)
	{
		_bAllowAdditionalColors = true;
		_bAllowAdditionalColors = bAllowAdditionalColors;
		_bAllowEmptyColor = bAllowEmptyColor;
		_bUseColorDialogImmediately = bUseColorDialogImmediately;
	}

	public virtual object AcceptEdit(TreeTableViewNode node, Control control)
	{
		if (_bUseColorDialogImmediately)
		{
			return null;
		}
		if (!(control.Controls[0] is ColorPicker colorPicker))
		{
			return null;
		}
		if (_namedColors != null)
		{
			object[] selectedNamedColor = colorPicker.SelectedNamedColor;
			if (selectedNamedColor != null)
			{
				return selectedNamedColor;
			}
		}
		return colorPicker.Color;
	}

	public virtual Control BeginEdit(TreeTableViewNode node, int nModelColumnIndex, char cImmediate, ref bool bEditComplete)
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
		if (_bUseColorDialogImmediately)
		{
			ColorDialog colorDialog = new ColorDialog();
			if (s_CustomColors != null)
			{
				colorDialog.CustomColors = s_CustomColors;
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
			s_CustomColors = colorDialog.CustomColors;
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
		Panel panel = new Panel();
		ColorPicker colorPicker = ((_namedColors != null) ? new ColorPicker(_namedColors, _bAllowAdditionalColors) : ((s_colors != null) ? new ColorPicker(s_colors) : ((!_bAllowEmptyColor) ? new ColorPicker() : new ColorPicker(bAllowAdditionalColors: true, _bAllowEmptyColor))));
		int num = (int)(view.Font.SizeInPoints * 3f);
		bounds.Height += 2;
		panel.Bounds = bounds;
		Button button = null;
		if (s_colors == null)
		{
			button = new Button();
			string text = "...";
			button.FlatStyle = FlatStyle.System;
			button.Text = text;
			button.Size = new Size(num, bounds.Height);
			button.Location = new Point(bounds.Width - num, 0);
			button.Font = view.Font;
			button.Tag = nodeIndexCellData;
			button.Click += OnButtonClick;
			bounds.Width -= num;
		}
		bounds.Location = Point.Empty;
		colorPicker.Bounds = bounds;
		object obj = node.CellValues[nModelColumnIndex];
		if (obj is Color)
		{
			Color color = default(Color);
			Color color2 = (Color)obj;
			color = Color.FromArgb(color2.R, color2.G, color2.B);
			colorPicker.Color = color;
		}
		else if (NamedColorHelper.IsNamedColor(obj))
		{
			colorPicker.SelectedNamedColor = (object[])obj;
		}
		colorPicker.Tag = obj?.GetType();
		panel.Controls.Add(colorPicker);
		if (s_colors == null)
		{
			panel.Controls.Add(button);
		}
		return panel;
	}

	internal void OnButtonClick(object sender, EventArgs e)
	{
		if ((sender as Button).Tag is NodeIndexCellData nodeIndexCellData)
		{
			ColorDialog colorDialog = new ColorDialog();
			if (s_CustomColors != null)
			{
				colorDialog.CustomColors = s_CustomColors;
			}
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
			if (nodeIndexCellData.Node.CellValues[nodeIndexCellData.ColumnIndex] is Color)
			{
				colorDialog.Color = (Color)nodeIndexCellData.Node.CellValues[nodeIndexCellData.ColumnIndex];
			}
			else if (NamedColorHelper.IsNamedColor(nodeIndexCellData.Node.CellValues[nodeIndexCellData.ColumnIndex]))
			{
				colorDialog.Color = NamedColorHelper.GetColor((object[])nodeIndexCellData.Node.CellValues[nodeIndexCellData.ColumnIndex]);
			}
			nodeIndexCellData.Node.EndEdit(nodeIndexCellData.ColumnIndex, bCancel: true);
			s_CustomColors = colorDialog.CustomColors;
			if (modelNode is IPropertyNode5)
			{
				((IPropertyNode5)modelNode).OnDialogClosed();
			}
			if (colorDialog.ShowDialog(view) == DialogResult.OK)
			{
				modelNode.SetValue(nodeIndexCellData.ColumnIndex, colorDialog.Color);
			}
		}
	}

	public virtual bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		return _bUseColorDialogImmediately;
	}
}
