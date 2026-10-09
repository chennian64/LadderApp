using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class ColorFontTreeTableViewRenderer : LabelTreeTableViewRenderer
{
	private static Brush blackBrush = new SolidBrush(Color.Black);

	private static ITreeTableViewRenderer s_colorLabel = new ColorFontTreeTableViewRenderer(bPathEllipses: false);

	public static ITreeTableViewRenderer ColorLabel => s_colorLabel;

	public ColorFontTreeTableViewRenderer(bool bPathEllipses)
		: base(bPathEllipses)
	{
	}

	public override void DrawCell(TreeTableViewNode node, int nColumnIndex, Graphics g)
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
		ColorFont colorFont = (ColorFont)node.CellValues[nColumnIndex];
		StringFormat leftFormat = _leftFormat;
		Rectangle bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.CellLabel);
		Region clip = g.Clip;
		try
		{
			g.IntersectClip(bounds);
			using Brush brush2 = new SolidBrush(view.ForeColor);
			using (Brush brush = new SolidBrush(colorFont.Color))
			{
				g.FillRectangle(blackBrush, bounds.X + 4, bounds.Y + 4, bounds.Height - 7, bounds.Height - 7);
				g.FillRectangle(brush, bounds.X + 5, bounds.Y + 5, bounds.Height - 9, bounds.Height - 9);
			}
			bounds.X += bounds.Height + 5;
			bounds.Width -= bounds.Height + 5;
			string s = ConvertToString(colorFont.Font);
			g.DrawString(s, view.Font, brush2, bounds, leftFormat);
		}
		finally
		{
			g.Clip = clip;
		}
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
