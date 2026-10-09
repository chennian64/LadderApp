using System;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLPinGroupCell : AbstractNWLBasicCell
{
	private IPinGroup _pinGroup;

	private NWLPinGroupNameTextCell _pinGroupNameTextCell;

	private Rectangle _rPlusBounds = Rectangle.Empty;

	public override Rectangle DisplayRectangle => new Rectangle(0, 0, base.Width, base.Height);

	public NWLPinGroupNameTextCell GroupNameTextCell
	{
		get
		{
			return _pinGroupNameTextCell;
		}
		set
		{
			if (_pinGroupNameTextCell != null)
			{
				_pinGroupNameTextCell.Click -= OnDoubleClick;
				_pinGroupNameTextCell.DoubleClick -= OnDoubleClick;
			}
			else
			{
				_pinGroupNameTextCell = value;
				_pinGroupNameTextCell.Click += OnDoubleClick;
				_pinGroupNameTextCell.DoubleClick += OnDoubleClick;
			}
		}
	}

	public IPinGroup PinGroup => _pinGroup;

	public NWLPinGroupCell(IPinGroup pinGroup)
	{
		_pinGroup = pinGroup;
		_nItemId = _pinGroup.IdBox;
		base.Tag = NWLElementPosition.Combine(_nItemId, 105553116266496L);
	}

	protected override void OnClick(EventArgs e)
	{
		base.OnClick(e);
		Point pointControl = base.Control.PointToClient(System.Windows.Forms.Control.MousePosition);
		Point pt = base.Control.PointToCanvas(pointControl);
		if (_rPlusBounds.Contains(pt))
		{
			Common.ExecuteInsertInputCommand();
		}
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Color color = (base.Selected ? Color.FromArgb(247, 226, 234) : base.BackColor);
		Color color2 = ControlPaint.Dark(color);
		using (new SolidBrush(color))
		{
			using Pen pen = new Pen(color2, 1f);
			e.Graphics.DrawRectangle(pen, base.AbsoluteBounds);
		}
		if (base.Focused)
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			absoluteBounds.Inflate(-2, -2);
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteBounds, color2, color);
		}
		DrawExtensibleInputParenthesis(e.Graphics);
	}

	private void DrawExtensibleInputParenthesis(Graphics graphics)
	{
		int num = base.Cells.Count((GfxCell p) => p is NWLUnselectableTextCell && (p as NWLUnselectableTextCell).Extensible);
		if (num <= 0)
		{
			return;
		}
		int num2 = -1;
		int num3 = -1;
		int num4 = -1;
		foreach (GfxCell item in base.Cells.Where((GfxCell p) => p is NWLUnselectableTextCell && (p as NWLUnselectableTextCell).Extensible))
		{
			int num5 = (item.AbsoluteBounds.Top + item.AbsoluteBounds.Bottom) / 2;
			if (num2 == -1)
			{
				num2 = num5;
			}
			if (num3 < num5)
			{
				num3 = num5;
			}
			if (item.AbsoluteBounds.Bottom > num2)
			{
				num4 = Math.Max(num4, item.AbsoluteBounds.Width);
			}
		}
		int num6 = base.AbsoluteBounds.Left + num4;
		int xRight = num6;
		_rPlusBounds = Common.DrawParenthesis(graphics, num, num2, num3, num6, xRight);
	}

	protected override void OnDoubleClick(EventArgs e)
	{
		OnDoubleClick(this, e);
	}

	protected void OnDoubleClick(object sender, EventArgs e)
	{
		base.OnDoubleClick(e);
		if (_pinGroup is ICollapsiblePinGroup)
		{
			(_pinGroup as ICollapsiblePinGroup).ToggleState();
		}
	}
}
