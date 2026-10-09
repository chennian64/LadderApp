using System;
using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class OpacityValueTreeTableViewEditor : ITreeTableViewEditor3, ITreeTableViewEditor2, ITreeTableViewEditor
{
	private class ImmediateModification
	{
		private int _columnIndex;

		private TreeTableViewNode _viewNode;

		internal ImmediateModification(TreeTableViewNode viewNode, int columnIndex, ColorAlphaControl control)
		{
			_viewNode = viewNode;
			_columnIndex = columnIndex;
			control.ValueChanged += OnValueChanged;
		}

		private void OnValueChanged(object sender, EventArgs e)
		{
			ColorAlphaControl colorAlphaControl = sender as ColorAlphaControl;
			_viewNode.View.GetModelNode(_viewNode).SetValue(_columnIndex, colorAlphaControl.Value);
		}
	}

	private Color _color;

	public bool ImmediateUpdate => true;

	public OpacityValueTreeTableViewEditor(uint uiColor)
	{
		int red = (int)((uiColor & 0xFF0000) >> 16);
		int green = (int)((uiColor & 0xFF00) >> 8);
		int blue = (int)(uiColor & 0xFF);
		_color = Color.FromArgb(255, red, green, blue);
	}

	public object AcceptEdit(TreeTableViewNode node, Control control)
	{
		return ((ColorAlphaControl)control).Value;
	}

	public Control BeginEdit(TreeTableViewNode node, int nModelColumnIndex, char cImmediate, ref bool bEditComplete)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		if (node.View == null)
		{
			throw new ArgumentException("The node is not associated with a view.");
		}
		object value = node.CellValues[nModelColumnIndex];
		ColorAlphaControl colorAlphaControl = new ColorAlphaControl();
		colorAlphaControl.Initialize(node.GetBounds(nModelColumnIndex, CellBoundsPortion.Editable), value, _color);
		new ImmediateModification(node, nModelColumnIndex, colorAlphaControl);
		return colorAlphaControl;
	}

	public long GetPositionOffset(Control control)
	{
		return 0L;
	}

	public bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		return false;
	}

	public void SetPositionOffset(long lPositionOffset, Control control)
	{
	}
}
