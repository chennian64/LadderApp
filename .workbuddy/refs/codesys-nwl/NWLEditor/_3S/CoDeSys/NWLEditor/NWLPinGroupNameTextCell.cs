using System;
using System.Drawing;
using System.Windows.Forms;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLPinGroupNameTextCell : NWLTextCell
{
	private GroupState _groupState;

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

	public NWLPinGroupNameTextCell(string stText, GroupState groupState)
	{
		base.Text = stText;
		_groupState = groupState;
	}

	protected override void OnGotFocus(EventArgs e)
	{
		base.Parent.Focus();
		base.Parent.Selected = true;
	}

	protected override void OnClick(EventArgs e)
	{
		if (e is MouseEventArgs mouseEventArgs && base.Control.PointToCell(this, new Point(mouseEventArgs.X, mouseEventArgs.Y)).X < base.Height)
		{
			base.OnClick(e);
		}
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
		e.Graphics.DrawString(base.Text, base.Font, brush, base.AbsoluteBounds, _format);
		Pen pen = PaintObjects.GetPen(ControlPaint.Light(base.ForeColor));
		Rectangle rect = new Rectangle(base.AbsoluteLocation, new Size(base.Height, base.Height));
		rect.Inflate(-3, -3);
		rect.Height--;
		rect.Width--;
		e.Graphics.DrawRectangle(pen, rect);
		e.Graphics.DrawLine(pen, rect.Left, (rect.Top + rect.Bottom) / 2, rect.Right, (rect.Top + rect.Bottom) / 2);
		if (_groupState == GroupState.Collapsed)
		{
			e.Graphics.DrawLine(pen, (rect.Left + rect.Right) / 2, rect.Top, (rect.Left + rect.Right) / 2, rect.Bottom);
		}
		DrawMessageIndication(e.Graphics);
	}

	public override Size GetPreferredSize(Graphics measurementGraphics)
	{
		Size preferredSize = GetPreferredSize(measurementGraphics);
		preferredSize.Width++;
		return preferredSize;
	}
}
