using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.ControlsContrib.Common;

namespace Inovance.InoPro.InoControls;

public class ToolBarEx : ToolBar
{
	private SolidBrush _brushControlL;

	private ToolBarButton _capturedButton;

	private Color _colorBack;

	private Color _colorHighlightDark;

	private Color _colorHighlightLight;

	private Color _colorHighlightMedium;

	public ToolBarEx()
	{
		SetStyle(ControlStyles.AllPaintingInWmPaint, value: true);
		SetStyle(ControlStyles.DoubleBuffer, value: true);
		SetStyle(ControlStyles.UserPaint, value: true);
		DefineColors();
		DefineBrushes();
	}

	private void DefineBrushes()
	{
		_brushControlL = new SolidBrush(ColorHelper.CalculateColor(_colorBack, Color.White, 200));
	}

	private void DefineColors()
	{
		_colorHighlightDark = SystemColors.Highlight;
		_colorHighlightMedium = Color.FromArgb(95, _colorHighlightDark);
		_colorHighlightLight = Color.FromArgb(70, _colorHighlightDark);
		_colorBack = SystemColors.Control;
	}

	private ToolBarButtonState GetButtonState(ToolBarButton button)
	{
		if (button.Style == ToolBarButtonStyle.Separator)
		{
			return ToolBarButtonState.None;
		}
		Point pt = PointToClient(Control.MousePosition);
		if (_capturedButton == null)
		{
			if (button.Rectangle.Contains(pt))
			{
				return ToolBarButtonState.Hover;
			}
			if (!button.Pushed)
			{
				return ToolBarButtonState.None;
			}
			return ToolBarButtonState.Pressed;
		}
		if (_capturedButton == button)
		{
			if (button.Rectangle.Contains(pt))
			{
				return ToolBarButtonState.Pressed;
			}
			return ToolBarButtonState.Hover;
		}
		if (!button.Pushed)
		{
			return ToolBarButtonState.None;
		}
		return ToolBarButtonState.Pressed;
	}

	protected override void OnMouseDown(MouseEventArgs e)
	{
		base.OnMouseDown(e);
		if (e.Button != MouseButtons.Left)
		{
			return;
		}
		foreach (ToolBarButton button in base.Buttons)
		{
			if (button.Rectangle.Contains(e.X, e.Y) && button.Style != ToolBarButtonStyle.Separator)
			{
				base.Capture = true;
				_capturedButton = button;
				Invalidate();
				Update();
				break;
			}
		}
	}

	protected override void OnMouseUp(MouseEventArgs e)
	{
		base.OnMouseUp(e);
		base.Capture = false;
		_capturedButton = null;
		Invalidate();
		Update();
	}

	protected override void OnPaint(PaintEventArgs e)
	{
		foreach (ToolBarButton button in base.Buttons)
		{
			if (button.Visible)
			{
				PaintButton(e.Graphics, button);
			}
		}
	}

	private void PaintButton(Graphics g, ToolBarButton button)
	{
		ToolBarButtonState buttonState = GetButtonState(button);
		PaintButtonBackground(g, button, buttonState);
		if (button.Style == ToolBarButtonStyle.Separator)
		{
			PaintSeparator(g, button);
		}
		else
		{
			PaintImage(g, button, buttonState);
		}
	}

	private void PaintButtonBackground(Graphics g, ToolBarButton button, ToolBarButtonState state)
	{
		switch (state)
		{
		case ToolBarButtonState.None:
			g.FillRectangle(Brushes.White, button.Rectangle);
			g.FillRectangle(_brushControlL, button.Rectangle);
			break;
		case ToolBarButtonState.Hover:
		{
			Rectangle rectangle2 = button.Rectangle;
			rectangle2.Width--;
			rectangle2.Height--;
			using Pen pen2 = new Pen(_colorHighlightDark);
			g.FillRectangle(Brushes.White, rectangle2);
			using (SolidBrush brush2 = new SolidBrush(_colorHighlightLight))
			{
				g.FillRectangle(brush2, rectangle2);
				g.DrawRectangle(pen2, rectangle2);
			}
			if (button.Style == ToolBarButtonStyle.DropDownButton)
			{
				g.DrawLine(pen2, rectangle2.Right - 11, rectangle2.Top, rectangle2.Right - 11, rectangle2.Bottom);
			}
			break;
		}
		case ToolBarButtonState.Pressed:
		{
			Rectangle rectangle = button.Rectangle;
			rectangle.Width--;
			rectangle.Height--;
			using Pen pen = new Pen(_colorHighlightDark);
			g.FillRectangle(Brushes.White, rectangle);
			using (SolidBrush brush = new SolidBrush(_colorHighlightMedium))
			{
				g.FillRectangle(brush, rectangle);
				g.DrawRectangle(pen, rectangle);
			}
			if (button.Style == ToolBarButtonStyle.DropDownButton)
			{
				g.DrawLine(pen, rectangle.Right - 11, rectangle.Top, rectangle.Right - 11, rectangle.Bottom);
			}
			break;
		}
		}
	}

	private void PaintImage(Graphics g, ToolBarButton button, ToolBarButtonState state)
	{
		Image image = null;
		if (base.ImageList != null && button.ImageIndex >= 0 && button.ImageIndex < base.ImageList.Images.Count)
		{
			image = base.ImageList.Images[button.ImageIndex];
		}
		if (image == null)
		{
			return;
		}
		int num = button.Rectangle.Left + button.Rectangle.Width / 2 - image.Width / 2;
		int num2 = button.Rectangle.Top + button.Rectangle.Height / 2 - image.Height / 2;
		if (button.Style == ToolBarButtonStyle.DropDownButton && base.DropDownArrows)
		{
			num -= 6;
			g.DrawLine(Pens.Black, button.Rectangle.Right - 9, button.Rectangle.Top + button.Rectangle.Height / 2 - 1, button.Rectangle.Right - 5, button.Rectangle.Top + button.Rectangle.Height / 2 - 1);
			g.DrawLine(Pens.Black, button.Rectangle.Right - 8, button.Rectangle.Top + button.Rectangle.Height / 2, button.Rectangle.Right - 6, button.Rectangle.Top + button.Rectangle.Height / 2);
			g.DrawLine(Pens.Black, button.Rectangle.Right - 7, button.Rectangle.Top + button.Rectangle.Height / 2, button.Rectangle.Right - 7, button.Rectangle.Top + button.Rectangle.Height / 2 + 1);
		}
		if (!button.Enabled)
		{
			ControlPaint.DrawImageDisabled(g, image, num, num2, SystemColors.HighlightText);
			return;
		}
		switch (state)
		{
		case ToolBarButtonState.None:
		{
			Bitmap bitmap2 = new Bitmap((Bitmap)image);
			Color color3 = Color.FromArgb(0, 0, 0, 0);
			for (int k = 0; k < image.Width; k++)
			{
				for (int l = 0; l < image.Height; l++)
				{
					Color pixel = bitmap2.GetPixel(k, l);
					if (pixel != color3)
					{
						int green = pixel.G + 76 - (pixel.G + 32) / 64 * 19;
						int blue = pixel.B + 76 - (pixel.B + 32) / 64 * 19;
						pixel = Color.FromArgb(pixel.R + 76 - (pixel.R + 32) / 64 * 19, green, blue);
						bitmap2.SetPixel(k, l, pixel);
					}
				}
			}
			g.DrawImage(bitmap2, num, num2);
			break;
		}
		case ToolBarButtonState.Hover:
		{
			Bitmap bitmap = new Bitmap((Bitmap)image);
			Color color = Color.FromArgb(154, 156, 146);
			Color color2 = Color.FromArgb(0, 0, 0, 0);
			for (int i = 0; i < image.Width; i++)
			{
				for (int j = 0; j < image.Height; j++)
				{
					if (bitmap.GetPixel(i, j) != color2)
					{
						bitmap.SetPixel(i, j, color);
					}
				}
			}
			g.DrawImage(bitmap, num + 1, num2 + 1);
			g.DrawImage(image, num - 1, num2 - 1);
			break;
		}
		case ToolBarButtonState.Pressed:
			g.DrawImage(image, num, num2);
			break;
		}
	}

	private void PaintSeparator(Graphics g, ToolBarButton button)
	{
		int num = (button.Rectangle.Left + button.Rectangle.Right) / 2;
		int top = button.Rectangle.Top;
		int y = button.Rectangle.Bottom - 1;
		using Pen pen = new Pen(ControlPaint.Dark(BackColor));
		g.DrawLine(pen, num, top, num, y);
	}
}
