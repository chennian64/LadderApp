using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class IndentationGuideExtension : TextAreaExtension, IDisposable
{
	private SynEdControl _control;

	private bool _disposed;

	private Pen _pen;

	private TextArea _textArea;

	private const byte COMMENT = 19;

	private const byte DOC_COMMENT = 25;

	private static readonly List<byte> _invalidTokens = new List<byte>
	{
		Token.WHITESPACE,
		Token.TAB,
		19,
		25
	};

	public IndentationGuideExtension(TextArea textArea)
	{
		_textArea = textArea;
		_control = _textArea.Owner;
		_pen = new Pen(Brushes.Gray);
		_pen.DashStyle = DashStyle.Dot;
	}

	public void Dispose()
	{
		Dispose(disposing: true);
		GC.SuppressFinalize(this);
	}

	protected virtual void Dispose(bool disposing)
	{
		if (!_disposed)
		{
			if (_pen != null)
			{
				_pen.Dispose();
				_pen = null;
			}
			_disposed = true;
		}
	}

	~IndentationGuideExtension()
	{
		Dispose(disposing: false);
	}

	public override void PaintValidLine(Graphics g, int nScreenLine, int nPhysicalLine, int nStart, int nEnd, int y)
	{
		if (!_control.Properties.ViewIndentationGuides)
		{
			return;
		}
		string lineText = _control.Buffer.GetLineText(nPhysicalLine);
		Token cacheToken = _control.GetCacheToken(nScreenLine);
		if (cacheToken == null)
		{
			return;
		}
		bool flag = false;
		Token token;
		for (token = cacheToken; token != null; token = token.Next)
		{
			if (_invalidTokens.Count((byte it) => token.Id == it) == 0)
			{
				flag = true;
				break;
			}
		}
		if (!flag)
		{
			return;
		}
		for (int i = 0; i < lineText.Length && char.IsWhiteSpace(lineText, i); i++)
		{
			int length = TextUtilities.TabsToSpaces(lineText.Substring(0, i), _control.Properties.IndentSize).Length;
			if (length != 0 && length % _control.Properties.IndentSize == 0)
			{
				object obj = _control.OffsetToXY(nPhysicalLine, i);
				if (obj != null && obj is Point { X: var x })
				{
					int y2 = ((Point)obj).Y;
					int y3 = ((Point)obj).Y + _textArea.LineHeight;
					g.DrawLine(_pen, x, y2, x, y3);
				}
			}
		}
	}
}
