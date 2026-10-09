using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class DropDownEditableTreeTableViewRenderer : LabelTreeTableViewRenderer
{
	private short _defaultValue;

	private string _stDefaultEnty;

	public DropDownEditableTreeTableViewRenderer(bool bPathEllipses, short DefaultValue, string stDefaultEntry)
		: base(bPathEllipses)
	{
		_defaultValue = DefaultValue;
		if (stDefaultEntry == string.Empty)
		{
			_stDefaultEnty = Strings.DropDown_StyleValue;
		}
		else
		{
			_stDefaultEnty = stDefaultEntry;
		}
	}

	public override void DrawCell(TreeTableViewNode node, int nModelColumnIndex, Graphics g)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		if (g == null)
		{
			throw new ArgumentNullException("g");
		}
		TreeTableView view = node.View;
		if (view == null)
		{
			throw new ArgumentException("The node is not associated with a view.");
		}
		string text = ConvertToString(node.CellValues[nModelColumnIndex]);
		if (text == null)
		{
			return;
		}
		text = text.Replace("\r\n", "  ").Replace("\r", "  ").Replace("\n", "  ");
		StringFormat stringFormat = GetStringFormat(view, nModelColumnIndex);
		Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel);
		bounds.X += 2;
		bounds.Width -= 2;
		using (Brush brush = GetBackColorBrush(node, nModelColumnIndex))
		{
			g.FillRectangle(brush, bounds);
		}
		string s = ((!text.Equals(_defaultValue.ToString())) ? text : _stDefaultEnty);
		using Brush brush2 = GetForeColorBrush(node, nModelColumnIndex);
		using Font font = new Font(view.Font, GetFontStyle(node, nModelColumnIndex));
		g.DrawString(s, font, brush2, bounds, stringFormat);
	}
}
