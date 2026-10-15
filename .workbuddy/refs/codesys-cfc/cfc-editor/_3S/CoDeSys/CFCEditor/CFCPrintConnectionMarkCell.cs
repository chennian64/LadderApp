using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Text;
using System.Runtime.CompilerServices;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCPrintConnectionMarkCell : GfxCell, ICFCPrintConnectionMarkCell, IGfxCell
{
	private static readonly StringFormat s_stringFormat;

	public override Size PreferredSize
	{
		get
		{
			GfxEdControl control = base.Control;
			if (control != null)
			{
				using (Graphics graphics = control.CreateGraphics())
				{
					return graphics.MeasureString(base.Text, base.Font, -1, s_stringFormat).ToSize();
				}
			}
			return base.Size;
		}
	}

	public override bool UserCanMove => false;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => false;

	public override Rectangle DisplayRectangle => new Rectangle(Point.Empty, base.Size);

	IEnumerable<IGfxCell> IGfxCell.Cells
	{
		get
		{
			if (Cells == null)
			{
				yield break;
			}
			foreach (GfxCell cell in Cells)
			{
				if (cell is IGfxCell)
				{
					yield return (IGfxCell)cell;
				}
			}
		}
	}

	IGfxCell IGfxCell.Parent
	{
		get
		{
			GfxCell parent = base.Parent;
			return (IGfxCell)(object)((parent is IGfxCell) ? parent : null);
		}
	}

	static CFCPrintConnectionMarkCell()
	{
		s_stringFormat = new StringFormat(StringFormat.GenericDefault);
		s_stringFormat.Alignment = StringAlignment.Center;
		s_stringFormat.FormatFlags = StringFormatFlags.NoWrap | StringFormatFlags.NoClip;
		s_stringFormat.HotkeyPrefix = HotkeyPrefix.None;
		s_stringFormat.LineAlignment = StringAlignment.Center;
		s_stringFormat.Trimming = StringTrimming.None;
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		e.Graphics.FillRectangle(Brushes.White, base.AbsoluteBounds);
		e.Graphics.DrawRectangle(new Pen(Brushes.Black), base.AbsoluteBounds);
		using Brush brush = new SolidBrush(Color.Black);
		e.Graphics.DrawString(base.Text, base.Font, brush, base.AbsoluteBounds, s_stringFormat);
	}

	public override Size GetPreferredSize(Graphics measurementGraphics)
	{
		if (measurementGraphics == null)
		{
			throw new ArgumentNullException("measurementGraphics");
		}
		return measurementGraphics.MeasureString(base.Text, base.Font).ToSize();
	}

	IGfxCell IGfxCell.GetChildAt(Point point)
	{
		GfxCell childAt = GetChildAt(point);
		return (IGfxCell)(object)((childAt is IGfxCell) ? childAt : null);
	}

	bool IGfxCell.Contains(IGfxCell cell, bool recursive)
	{
		if (cell is GfxCell)
		{
			return Contains((GfxCell)(object)cell, recursive);
		}
		return false;
	}

	[SpecialName]
	Rectangle IGfxCell.get_Bounds()
	{
		return base.Bounds;
	}

	[SpecialName]
	string IGfxCell.get_Text()
	{
		return base.Text;
	}

	[SpecialName]
	bool IGfxCell.get_Enabled()
	{
		return base.Enabled;
	}

	[SpecialName]
	bool IGfxCell.get_Visible()
	{
		return base.Visible;
	}

	void IGfxCell.Focus()
	{
		Focus();
	}
}
