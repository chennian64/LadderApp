using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class Chunk : Token
{
	private bool _bVisible;

	private bool _bAccessible;

	private SyntaxStyle _style;

	private int _nWidth;

	private int _nInlineTextBoxWidth;

	private int[] _positions;

	private IInlineTextBox _inlineTextBox;

	internal const int LEFT_OFFSET = 5;

	public bool Visible => _bVisible;

	public bool Accessible => _bAccessible;

	public SyntaxStyle Style
	{
		get
		{
			return _style;
		}
		internal set
		{
			_style = value;
		}
	}

	public int Width => _nWidth;

	public IInlineTextBox InlineTextBox => _inlineTextBox;

	public Chunk(int nWidth, int nOffset)
		: base(Token.NULL, nOffset, 0)
	{
		_nWidth = nWidth;
	}

	public Chunk(byte nId, int nOffset, int nLength)
		: base(nId, nOffset, nLength)
	{
		_bAccessible = true;
	}

	public int OffsetToX(int nOffset)
	{
		if (!_bVisible)
		{
			return 0;
		}
		return _positions[nOffset];
	}

	public int XToOffset(int x, bool bRound, out IInlineTextBox hitInlineTextBox, out int hitInlineTextBoxLeft, out int hitInlineTextBoxWidth)
	{
		return XToOffset(x, -1, bRound, out hitInlineTextBox, out hitInlineTextBoxLeft, out hitInlineTextBoxWidth);
	}

	public int XToOffset(int x, int nChunkStartX, bool bRound, out IInlineTextBox hitInlineTextBox, out int hitInlineTextBoxLeft, out int hitInlineTextBoxWidth)
	{
		hitInlineTextBox = null;
		hitInlineTextBoxLeft = 0;
		hitInlineTextBoxWidth = 0;
		if (!_bVisible)
		{
			if (bRound && _nWidth - x < x)
			{
				return _nOffset + _nLength;
			}
			return _nOffset;
		}
		for (int i = 0; i < _nLength; i++)
		{
			int num = _positions[i];
			int num2 = ((i == _nLength - 1) ? _nWidth : _positions[i + 1]);
			if (num2 <= x)
			{
				continue;
			}
			if (_inlineTextBox != null && x > _nWidth - _nInlineTextBoxWidth)
			{
				hitInlineTextBox = _inlineTextBox;
				if (nChunkStartX > -1)
				{
					hitInlineTextBoxLeft = nChunkStartX + _nWidth - _nInlineTextBoxWidth;
				}
				else
				{
					hitInlineTextBoxLeft = 5 + _nWidth - _nInlineTextBoxWidth;
				}
				hitInlineTextBoxWidth = _nInlineTextBoxWidth;
			}
			int num3 = num2;
			if (i == _positions.Length - 1 && _inlineTextBox != null)
			{
				num3 -= _nInlineTextBoxWidth;
			}
			if (!bRound || num3 - x > x - num)
			{
				return _nOffset + i;
			}
			return _nOffset + i + 1;
		}
		return -1;
	}

	public void Init(string stText, ITabExpander expander, int x, SyntaxStyle[] styles, Graphics g, IInlineTextBox inlineTextBox)
	{
		if (base.Id < styles.Length && _nOffset < stText.Length)
		{
			_style = styles[base.Id];
			_inlineTextBox = inlineTextBox;
			if (_nLength == 1 && stText[_nOffset] == '\t')
			{
				_bVisible = false;
				_nWidth = expander.GetNextTabStop(x, _nOffset + _nLength) - x;
			}
			else
			{
				_bVisible = true;
				_nWidth = TextRenderer.GetWidth(g, _style.FontHandle, stText.Substring(_nOffset, _nLength), out _positions);
			}
			if (_inlineTextBox != null)
			{
				_nInlineTextBoxWidth = _inlineTextBox.CalculateWidth(g);
				_nWidth += _nInlineTextBoxWidth;
			}
		}
	}

	public static int PaintChunkList(string stText, Chunk chunks, Graphics gfx, int x, int y, int nHeight, Color backgroundColor)
	{
		int num = 5;
		while (chunks != null)
		{
			Chunk chunk = chunks;
			int num2 = 0;
			int num3 = 0;
			while (chunks != null && chunk.Style == chunks.Style && chunk.Visible == chunks.Visible && chunk.Accessible == chunks.Accessible)
			{
				num3 += chunks.Length;
				num2 += chunks.Width;
				if (chunks.InlineTextBox != null)
				{
					chunks = (Chunk)chunks.Next;
					break;
				}
				chunks = (Chunk)chunks.Next;
				if (chunks == null || chunks.InlineTextBox != null)
				{
					break;
				}
			}
			if (chunk.Accessible)
			{
				if (chunk.Style.BackgroundColor.R != backgroundColor.R || chunk.Style.BackgroundColor.G != backgroundColor.G || chunk.Style.BackgroundColor.B != backgroundColor.B)
				{
					Brush backgroundBrush = chunk.Style.BackgroundBrush;
					gfx.FillRectangle(backgroundBrush, x + num, y, num2, nHeight);
				}
				if (chunk.Visible)
				{
					string stText2 = stText.Substring(chunk.Offset, num3);
					TextRenderer.Draw(gfx, x + num, y, Alignment.Left, chunk.Style.FontHandle, chunk.Style.ForegroundColor, stText2);
					if (chunk.InlineTextBox != null)
					{
						int width = TextRenderer.GetWidth(gfx, chunk.Style.FontHandle, stText2);
						chunk.InlineTextBox.Paint(gfx, x + num + width, y, nHeight, backgroundColor);
					}
				}
			}
			num += num2;
		}
		return num;
	}

	public static int OffsetToX(Chunk chunks, int nOffset)
	{
		if (chunks != null && nOffset < chunks.Offset)
		{
			throw new ArgumentOutOfRangeException("nOffset");
		}
		int num = 5;
		while (chunks != null)
		{
			if (chunks.Accessible && nOffset < chunks.Offset + chunks.Length)
			{
				return num + chunks.OffsetToX(nOffset - chunks.Offset);
			}
			num += chunks.Width;
			chunks = (Chunk)chunks.Next;
		}
		return num;
	}

	public static int XToOffset(Chunk chunks, int x, bool bRound)
	{
		IInlineTextBox hitInlineTextBox;
		int hitInlineTextBoxLeft;
		return XToOffset(chunks, x, bRound, out hitInlineTextBox, out hitInlineTextBoxLeft, out hitInlineTextBoxLeft);
	}

	public static int XToOffset(Chunk chunks, int x, bool bRound, out IInlineTextBox hitInlineTextBox, out int hitInlineTextBoxLeft, out int hitInlineTextBoxWidth)
	{
		int num = 5;
		while (chunks != null)
		{
			if (chunks.Accessible && x < num + chunks.Width)
			{
				return chunks.XToOffset(x - num, num, bRound, out hitInlineTextBox, out hitInlineTextBoxLeft, out hitInlineTextBoxWidth);
			}
			num += chunks.Width;
			chunks = (Chunk)chunks.Next;
		}
		hitInlineTextBox = null;
		hitInlineTextBoxLeft = 0;
		hitInlineTextBoxWidth = 0;
		return -1;
	}
}
