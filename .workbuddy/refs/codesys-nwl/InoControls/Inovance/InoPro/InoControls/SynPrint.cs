using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class SynPrint
{
	private SynPrintChunk[] _chunks;

	private Properties _properties;

	private int _nFromLine;

	private int _nToLine;

	private int _nLineNumber;

	private int _nChunk;

	private bool _bPhysicalLineStarted;

	private static StringFormat SF_MARGIN;

	static SynPrint()
	{
		SF_MARGIN = new StringFormat(StringFormat.GenericTypographic);
		SF_MARGIN.Alignment = StringAlignment.Far;
	}

	public SynPrint(SynPrintChunk[] chunks, Properties properties, int nFromLine, int nToLine)
	{
		if (chunks == null)
		{
			throw new ArgumentNullException("chunks");
		}
		if (properties == null)
		{
			throw new ArgumentNullException("properties");
		}
		_chunks = chunks;
		_properties = properties;
		_nFromLine = nFromLine;
		_nToLine = nToLine;
		_nLineNumber = _nFromLine;
		_nChunk = 0;
		_bPhysicalLineStarted = true;
	}

	public bool PrintPage(Graphics g, Rectangle pageRect, out int nConsumedHeight)
	{
		if (g == null)
		{
			throw new ArgumentNullException("g");
		}
		int num = 0;
		int num2 = 0;
		int num3 = 0;
		int nTabWidth = 0;
		using (Font font = new Font(_properties.Font, _properties.ZoomedFontSize))
		{
			string text = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_";
			Size size = g.MeasureString(text, font).ToSize();
			num = size.Height + 1;
			num3 = size.Width / text.Length;
			nTabWidth = num3 * _properties.TabSize;
		}
		using (Font font2 = new Font(_properties.MarginFont, _properties.ZoomedMarginFontSize))
		{
			num2 = g.MeasureString("99999", font2).ToSize().Width;
		}
		Rectangle rectangle = new Rectangle(pageRect.X + num2 + 100, pageRect.Y, pageRect.Width - num2 - 100, pageRect.Height);
		Point point = new Point(pageRect.X + num2, pageRect.Y);
		Point location = rectangle.Location;
		while (_nChunk < _chunks.Length)
		{
			SynPrintChunk synPrintChunk = _chunks[_nChunk++];
			if (synPrintChunk.Line < _nFromLine)
			{
				continue;
			}
			if (synPrintChunk.Line > _nToLine)
			{
				nConsumedHeight = location.Y - rectangle.Top;
				return false;
			}
			using Font font3 = new Font(_properties.Font, _properties.ZoomedFontSize, _properties.SyntaxStyles[synPrintChunk.Id].FontStyle);
			using Brush brush4 = new SolidBrush(_properties.SyntaxStyles[synPrintChunk.Id].ForegroundColor);
			using Brush brush3 = new SolidBrush(_properties.SyntaxStyles[synPrintChunk.Id].BackgroundColor);
			int num4 = 0;
			if (synPrintChunk.Text == "\r" || synPrintChunk.Text == "\n" || synPrintChunk.Text == "\r\n")
			{
				location.X = rectangle.X;
				location.Y += num;
				point.Y += num;
				_bPhysicalLineStarted = true;
			}
			else
			{
				num4 = ((synPrintChunk.Id != Token.WHITESPACE) ? g.MeasureString(synPrintChunk.Text, font3).ToSize().Width : GetWhitespaceWidth(synPrintChunk.Text, location.X - rectangle.X, num3, nTabWidth));
				if (location.X + num4 > rectangle.Right)
				{
					location.X = rectangle.X;
					location.Y += num;
					point.Y += num;
				}
			}
			if (location.Y + num > rectangle.Bottom)
			{
				nConsumedHeight = location.Y - rectangle.Top;
				_nChunk--;
				return true;
			}
			if (_bPhysicalLineStarted)
			{
				using (Font font4 = new Font(_properties.MarginFont, _properties.ZoomedMarginFontSize))
				{
					using Brush brush2 = new SolidBrush(_properties.MarginForegroundColor);
					using Brush brush = new SolidBrush(_properties.MarginBackgroundColor);
					g.FillRectangle(brush, pageRect.X, point.Y, num2, num);
					int num5 = ++_nLineNumber;
					g.DrawString(num5.ToString(), font4, brush2, point, SF_MARGIN);
				}
				_bPhysicalLineStarted = false;
			}
			g.FillRectangle(brush3, location.X, location.Y, num4, num);
			g.DrawString(synPrintChunk.Text, font3, brush4, location.X, location.Y);
			location.X += num4;
		}
		nConsumedHeight = location.Y - rectangle.Top;
		return false;
	}

	private static int GetWhitespaceWidth(string stWhitespace, int x, int nCharWidth, int nTabWidth)
	{
		int num = x;
		for (int i = 0; i < stWhitespace.Length; i++)
		{
			x = ((stWhitespace[i] != '\t') ? (x + nCharWidth) : ((x / nTabWidth + 1) * nTabWidth));
		}
		return x - num;
	}
}
