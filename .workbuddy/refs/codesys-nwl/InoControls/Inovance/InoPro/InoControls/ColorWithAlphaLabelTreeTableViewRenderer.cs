using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class ColorWithAlphaLabelTreeTableViewRenderer : ColorLabelTreeTableViewRenderer
{
	private static Brush blackBrush = new SolidBrush(Color.Black);

	private static readonly ITreeTableViewRenderer s_colorLabel = new ColorWithAlphaLabelTreeTableViewRenderer(bPathEllipses: false);

	public new static ITreeTableViewRenderer ColorLabel => s_colorLabel;

	public ColorWithAlphaLabelTreeTableViewRenderer(bool bPathEllipses)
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
		ICellObjectHelper helperFromObject = GetHelperFromObject(node.CellValues[nModelColumnIndex]);
		StringFormat leftFormat = _leftFormat;
		Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel);
		Region clip = g.Clip;
		try
		{
			g.IntersectClip(bounds);
			using Brush brush2 = new SolidBrush(view.ForeColor);
			Color color = default(Color);
			color = ((helperFromObject.Color.A >= byte.MaxValue) ? helperFromObject.Color : Color.FromArgb(helperFromObject.Color.R, helperFromObject.Color.G, helperFromObject.Color.B));
			using (new Font("Tahoma", 12f, FontStyle.Bold))
			{
				using Brush brush = new SolidBrush(color);
				g.FillRectangle(blackBrush, bounds.X + 4, bounds.Y + 4, bounds.Height * 2 - 7, bounds.Height - 7);
				g.FillRectangle(brush, bounds.X + 5, bounds.Y + 5, bounds.Height * 2 - 9, bounds.Height - 9);
			}
			bounds.X += bounds.Height * 2 + 5;
			bounds.Width -= bounds.Height * 2 + 5;
			string s = helperFromObject.ConvertToString(this);
			using Font font2 = new Font(view.Font, GetFontStyle(node, nModelColumnIndex));
			g.DrawString(s, font2, brush2, bounds, leftFormat);
		}
		finally
		{
			g.Clip = clip;
		}
	}

	public override int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		return 220;
	}
}
