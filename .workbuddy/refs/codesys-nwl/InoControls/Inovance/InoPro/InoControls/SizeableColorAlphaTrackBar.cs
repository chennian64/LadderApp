using System;
using System.ComponentModel;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class SizeableColorAlphaTrackBar : UserControl, ISupportInitialize
{
	private Brush _BackgroundBrush = new HatchBrush(HatchStyle.LargeCheckerBoard, Color.LightGray, Color.White);

	private bool _bDragging;

	private bool _bJump;

	private Brush _Brush = new SolidBrush(Color.Blue);

	private Color _color = Color.Black;

	private Rectangle _colorRect = new Rectangle(0, 0, 100, 10);

	private Color _colTransparent = Color.White;

	private int _max = 255;

	private int _min;

	private int _scrollwidth;

	private Rectangle _Slider = new Rectangle(0, 0, 4, 10);

	private int _value;

	private IContainer components;

	private bool SliderDragging
	{
		get
		{
			return _bDragging;
		}
		set
		{
			if (_bDragging != value)
			{
				_bDragging = value;
				Invalidate();
			}
		}
	}

	private bool SliderJump
	{
		get
		{
			return _bJump;
		}
		set
		{
			if (_bJump != value)
			{
				_bJump = value;
				Invalidate();
			}
		}
	}

	public int Value
	{
		get
		{
			return _value;
		}
		set
		{
			if (value < _min)
			{
				value = _min;
			}
			if (value > _max)
			{
				value = _max;
			}
			if (value != _value)
			{
				_value = value;
				LayoutSliderParts();
				OnValueChanged(EventArgs.Empty);
			}
		}
	}

	public event EventHandler _ValueChanged;

	public SizeableColorAlphaTrackBar()
	{
		InitializeComponent();
	}

	public void BeginInit()
	{
	}

	public void EndInit()
	{
	}

	public void InitializeValues(int width, object value, int Min, int Max, Color Maincolor)
	{
		_value = (int)value;
		_min = Min;
		_max = Max;
		SetStyle(ControlStyles.UserPaint, value: true);
		SetStyle(ControlStyles.AllPaintingInWmPaint, value: true);
		SetStyle(ControlStyles.OptimizedDoubleBuffer, value: true);
		SetStyle(ControlStyles.SupportsTransparentBackColor, value: true);
		_Slider = default(Rectangle);
		AutoSize = false;
		base.Size = new Size(width, base.Height);
		_scrollwidth = width - 6;
		_colorRect.Location = new Point(base.Location.X, base.Location.Y - 2);
		_colorRect.Size = base.Size;
		_color = Maincolor;
		_colTransparent = default(Color);
		_colTransparent = Color.FromArgb(0, _color);
		Rectangle colorRect = _colorRect;
		colorRect.X--;
		colorRect.Width++;
		LinearGradientBrush brush = new LinearGradientBrush(colorRect, _color, _colTransparent, 180f);
		_Brush = brush;
		LayoutSliderParts();
	}

	private void LayoutSliderParts()
	{
		_ = _Slider;
		_Slider.Size = new Size(6, base.Height - 4);
		float num = _max - _min;
		float num2 = (float)_scrollwidth / num * (float)(Value - _min);
		_Slider.Location = Point.Round(new PointF(num2, 2f));
	}

	protected override void OnMouseDown(MouseEventArgs e)
	{
		base.OnMouseDown(e);
		if (e.Button == MouseButtons.Left)
		{
			SliderDragging = _Slider.Contains(e.Location);
			if (!SliderDragging)
			{
				SliderJump = _colorRect.Contains(e.Location);
			}
		}
	}

	protected override void OnMouseMove(MouseEventArgs e)
	{
		base.OnMouseMove(e);
		if (SliderDragging)
		{
			Value = ValueFromPoint(e.Location);
		}
	}

	protected override void OnMouseUp(MouseEventArgs e)
	{
		base.OnMouseUp(e);
		if (SliderDragging)
		{
			SliderDragging = false;
		}
		else if (SliderJump)
		{
			Value = ValueFromPoint(e.Location);
			SliderJump = false;
		}
	}

	protected override void OnPaint(PaintEventArgs e)
	{
		base.OnPaint(e);
		if (_Brush == null)
		{
			return;
		}
		e.Graphics.FillRectangle(_BackgroundBrush, _colorRect);
		e.Graphics.FillRectangle(_Brush, _colorRect);
		ControlPaint.DrawBorder3D(rectangle: new Rectangle(3, base.Height / 2 - 1, _scrollwidth, 2), graphics: e.Graphics, style: Border3DStyle.Sunken);
		using SolidBrush solidBrush = new SolidBrush(Color.Black);
		if (SliderDragging)
		{
			solidBrush.Color = Color.Gray;
		}
		e.Graphics.FillRectangle(solidBrush, _Slider);
		if (!SliderDragging)
		{
			Pen pen = new Pen(Color.Gray);
			e.Graphics.DrawRectangle(pen, _Slider);
		}
	}

	private void OnValueChanged(EventArgs eventArgs)
	{
		if (this._ValueChanged != null)
		{
			this._ValueChanged(this, eventArgs);
		}
		LayoutSliderParts();
		Invalidate();
	}

	private int ValueFromPoint(Point point)
	{
		float num = _max - _min;
		float num2 = (float)_scrollwidth / num;
		point.Offset(-3, 0);
		return (int)((float)point.X / num2);
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	private void InitializeComponent()
	{
		base.SuspendLayout();
		base.Name = "SizeableColorAlphaTrackBar";
		base.Size = new System.Drawing.Size(150, 20);
		base.ResumeLayout(false);
	}
}
