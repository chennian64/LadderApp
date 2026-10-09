using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class ColorLabelTreeTableViewRenderer : LabelTreeTableViewRenderer
{
	internal class CellColorObjectHelper : ICellObjectHelper
	{
		private Color _color;

		public Color Color => _color;

		public CellColorObjectHelper(Color c)
		{
			_color = c;
		}

		public string ConvertToString(ColorLabelTreeTableViewRenderer renderer)
		{
			return renderer.ConvertToString(_color);
		}
	}

	internal interface ICellObjectHelper
	{
		Color Color { get; }

		string ConvertToString(ColorLabelTreeTableViewRenderer renderer);
	}

	internal class NamedColorObjectHelper : ICellObjectHelper
	{
		private object[] _namedColor;

		public Color Color => NamedColorHelper.GetColor(_namedColor);

		public NamedColorObjectHelper(object[] namedColor)
		{
			if (!NamedColorHelper.IsNamedColor(namedColor))
			{
				throw new ArgumentException("namedColor");
			}
			_namedColor = namedColor;
		}

		public string ConvertToString(ColorLabelTreeTableViewRenderer renderer)
		{
			return NamedColorHelper.GetLocalizedName(_namedColor);
		}
	}

	private static Brush blackBrush = new SolidBrush(Color.Black);

	private static ITreeTableViewRenderer s_colorLabel = new ColorLabelTreeTableViewRenderer(bPathEllipses: false);

	public static ITreeTableViewRenderer ColorLabel => s_colorLabel;

	public ColorLabelTreeTableViewRenderer(bool bPathEllipses)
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
			bool flag = false;
			if (helperFromObject.Color.A < byte.MaxValue)
			{
				color = Color.FromArgb(helperFromObject.Color.R, helperFromObject.Color.G, helperFromObject.Color.B);
				flag = true;
			}
			else
			{
				color = helperFromObject.Color;
			}
			using (new Font("Tahoma", 12f, FontStyle.Bold))
			{
				using Brush brush = new SolidBrush(color);
				g.FillRectangle(blackBrush, bounds.X + 4, bounds.Y + 4, bounds.Height * 2 - 7, bounds.Height - 7);
				g.FillRectangle(brush, bounds.X + 5, bounds.Y + 5, bounds.Height * 2 - 9, bounds.Height - 9);
			}
			bounds.X += bounds.Height * 2 + 5;
			bounds.Width -= bounds.Height * 2 + 5;
			string s = helperFromObject.ConvertToString(this);
			if (flag && helperFromObject is CellColorObjectHelper)
			{
				s = GetHelperFromObject(color).ConvertToString(this);
			}
			using Font font2 = new Font(view.Font, GetFontStyle(node, nModelColumnIndex));
			g.DrawString(s, font2, brush2, bounds, leftFormat);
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

	internal ICellObjectHelper GetHelperFromObject(object cellValue)
	{
		if (cellValue is Color)
		{
			return new CellColorObjectHelper((Color)cellValue);
		}
		if (NamedColorHelper.IsNamedColor(cellValue))
		{
			return new NamedColorObjectHelper((object[])cellValue);
		}
		return new CellColorObjectHelper(Color.White);
	}

	public override int GetPreferredWidth(TreeTableViewNode node, int nModelColumnIndex, Graphics g)
	{
		int num = 5 + node.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel).Height * 2;
		return base.GetPreferredWidth(node, nModelColumnIndex, g) + num;
	}
}
