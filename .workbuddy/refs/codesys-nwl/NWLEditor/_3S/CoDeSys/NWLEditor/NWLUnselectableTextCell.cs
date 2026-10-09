using System;
using System.Drawing;
using System.Windows.Forms;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLUnselectableTextCell : NWLTextCell
{
	public bool Extensible { get; set; }

	public override bool UserCanSelect => true;

	public override Size PreferredSize
	{
		get
		{
			Size preferredSize = base.PreferredSize;
			preferredSize.Width += 5;
			return preferredSize;
		}
	}

	public override Rectangle DisplayRectangle => new Rectangle(0, 0, base.Width, base.Height);

	protected override void OnGotFocus(EventArgs e)
	{
		base.Parent.Focus();
		base.Parent.Selected = true;
	}

	protected override void OnClick(EventArgs e)
	{
		base.Control.SelectCell(base.Parent, bSelect: true);
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		if (_format == null)
		{
			_format = new StringFormat(StringFormat.GenericDefault);
			_format.Alignment = _alignment;
			_format.LineAlignment = StringAlignment.Center;
		}
		Brush brush = PaintObjects.GetBrush(base.ForeColor);
		e.Graphics.FillRectangle(PaintObjects.GetBrush(base.BackColor), base.AbsoluteBounds);
		if (base.BackColor == CommonDefinitions.SafetyStandardYellow)
		{
			ControlPaint.DrawBorder(e.Graphics, base.AbsoluteBounds, CommonDefinitions.SafetyDarkYellow, ButtonBorderStyle.Solid);
		}
		e.Graphics.DrawString(base.Text, base.Font, brush, base.AbsoluteBounds, _format);
		DrawMessageIndication(e.Graphics);
	}

	public override Size GetPreferredSize(Graphics measurementGraphics)
	{
		Size preferredSize = GetPreferredSize(measurementGraphics);
		preferredSize.Width++;
		return preferredSize;
	}
}
