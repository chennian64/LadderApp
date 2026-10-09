using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class ColoredFontViewRenderer : LabelTreeTableViewRenderer
{
	private bool _bShowColor;

	private static readonly Brush BLACK_BRUSH = new SolidBrush(Color.Black);

	public ColoredFontViewRenderer(bool bPathEllipses)
		: base(bPathEllipses)
	{
		_bShowColor = true;
	}

	public ColoredFontViewRenderer(bool bPathEllipses, bool bShowColor)
		: base(bPathEllipses)
	{
		_bShowColor = true;
		_bShowColor = bShowColor;
	}

	public override void DrawCell(TreeTableViewNode node, int nModelColumnIndex, Graphics g)
	{
		if (node == null || g == null)
		{
			return;
		}
		TreeTableView view = node.View;
		if (view == null || !(node.CellValues[nModelColumnIndex] is ColorFont { Font: not null } colorFont))
		{
			return;
		}
		Font value = new Font(colorFont.Font.Name, colorFont.Font.SizeInPoints, colorFont.Font.Style, GraphicsUnit.Point);
		StringFormat leftFormat = _leftFormat;
		Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel);
		using Brush brush2 = new SolidBrush(view.ForeColor);
		if (_bShowColor)
		{
			_ = colorFont.Color;
			using Brush brush = new SolidBrush(colorFont.Color);
			g.FillRectangle(BLACK_BRUSH, bounds.X + 4, bounds.Y + 4, bounds.Height - 7, bounds.Height - 7);
			g.FillRectangle(brush, bounds.X + 5, bounds.Y + 5, bounds.Height - 9, bounds.Height - 9);
		}
		bounds.X += bounds.Height + 5;
		bounds.Width -= bounds.Height;
		string text = ConvertToString(value);
		if (text != null)
		{
			g.DrawString(text, view.Font, brush2, bounds, leftFormat);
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
