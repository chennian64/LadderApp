using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class CategoryLabelTreeTableViewRenderer : LabelTreeTableViewRenderer
{
	private static ITreeTableViewRenderer s_categoryString = new CategoryLabelTreeTableViewRenderer(bPathEllipses: false);

	public static ITreeTableViewRenderer CategoryString => s_categoryString;

	public CategoryLabelTreeTableViewRenderer(bool bPathEllipses)
		: base(bPathEllipses)
	{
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
		StringFormat stringFormat = GetStringFormat(view, nModelColumnIndex);
		Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel);
		using Brush brush2 = new SolidBrush(view.ForeColor);
		using (new Font("Tahoma", 12f, FontStyle.Bold))
		{
			using Brush brush = new SolidBrush(TreeTableView.GridLineColor);
			g.FillRectangle(brush, bounds.X, bounds.Y, bounds.Width, bounds.Height);
		}
		g.DrawString(text, view.Font, brush2, bounds, stringFormat);
	}

	public override Rectangle GetEditableArea(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		return base.GetEditableArea(node, nColumnIndex, g);
	}

	public override int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		return base.GetPreferredWidth(node, nColumnIndex, g);
	}
}
