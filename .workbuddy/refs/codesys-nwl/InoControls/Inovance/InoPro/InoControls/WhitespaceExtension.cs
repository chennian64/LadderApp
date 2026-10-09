using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class WhitespaceExtension : TextAreaExtension, IDisposable
{
	private Brush _brush;

	private SynEdControl _control;

	private bool _disposed;

	private Font _font;

	private StringFormat _stringFormat;

	private TextArea _textArea;

	public WhitespaceExtension(TextArea textArea)
	{
		_textArea = textArea;
		_control = _textArea.Owner;
		_brush = new SolidBrush(_control.Properties.MarginFocusBorderColor);
		_font = new Font(FontFamily.GenericMonospace, _control.Properties.ZoomedFontSize);
		_stringFormat = new StringFormat();
		_stringFormat.Alignment = StringAlignment.Center;
		_stringFormat.LineAlignment = StringAlignment.Center;
	}

	public void Dispose()
	{
		Dispose(bDisposing: true);
		GC.SuppressFinalize(this);
	}

	protected virtual void Dispose(bool bDisposing)
	{
		if (!_disposed)
		{
			if (_brush != null)
			{
				_brush.Dispose();
				_brush = null;
			}
			if (_font != null)
			{
				_font.Dispose();
				_font = null;
			}
		}
		_disposed = true;
	}

	~WhitespaceExtension()
	{
		Dispose(bDisposing: false);
	}

	public override void PaintValidLine(Graphics g, int nScreenLine, int nPhysicalLine, int nStart, int nEnd, int y)
	{
		if (!_control.Properties.ViewWhitespace)
		{
			return;
		}
		string lineText = _control.Buffer.GetLineText(nPhysicalLine);
		for (int i = 0; i < lineText.Length; i++)
		{
			char c = lineText[i];
			if (c == '\t' || c == ' ')
			{
				object obj = _control.OffsetToXY(nPhysicalLine, i);
				object obj2 = _control.OffsetToXY(nPhysicalLine, i + 1);
				if (obj != null && obj is Point && obj2 != null && obj2 is Point)
				{
					int x = ((Point)obj).X;
					int y2 = ((Point)obj).Y;
					int x2 = ((Point)obj2).X;
					_ = ((Point)obj2).Y;
					string s = ((lineText[i] == '\t') ? "→" : "•");
					g.DrawString(s, SystemFonts.DefaultFont, _brush, new RectangleF(x, y2, x2 - x, _textArea.LineHeight), _stringFormat);
				}
			}
		}
	}

	public override void PropertiesChanged()
	{
		if (_brush != null)
		{
			_brush.Dispose();
			_brush = null;
		}
		if (_font != null)
		{
			_font.Dispose();
			_font = null;
		}
		_brush = new SolidBrush(_control.Properties.MarginFocusBorderColor);
		_font = new Font(FontFamily.GenericMonospace, _control.Properties.ZoomedFontSize);
	}
}
