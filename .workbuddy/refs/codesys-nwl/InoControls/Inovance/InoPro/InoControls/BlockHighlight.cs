using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class BlockHighlight : TextAreaExtension, IDisposable
{
	private bool _bDisposed;

	private Pen _blockHighlightPen;

	private SynEdControl _control;

	private TextArea _textArea;

	public BlockHighlight(TextArea textArea)
	{
		_textArea = textArea;
		_control = _textArea.Owner;
		_blockHighlightPen = new Pen(_control.Properties.BlockHighlightColor);
	}

	public void Dispose()
	{
		Dispose(bDisposing: true);
		GC.SuppressFinalize(this);
	}

	protected virtual void Dispose(bool bDisposing)
	{
		if (!_bDisposed && _blockHighlightPen != null)
		{
			_blockHighlightPen.Dispose();
			_blockHighlightPen = null;
		}
		_bDisposed = true;
	}

	~BlockHighlight()
	{
		Dispose(bDisposing: false);
	}

	private void DrawBlockMarkOfLine(Graphics g, int line, int lineOffset, int startLength, int nStart, int nEnd, int y)
	{
		int lineStartOffset = _control.Buffer.GetLineStartOffset(line);
		int num = lineOffset + lineStartOffset;
		if (num >= nStart && num < nEnd)
		{
			int num2 = ((Point)_control.OffsetToXY(line, lineOffset)).X - 1;
			int num3 = ((Point)_control.OffsetToXY(line, lineOffset + startLength)).X + 1;
			g.DrawRectangle(_blockHighlightPen, num2, y, num3 - num2, _textArea.LineHeight - 1);
		}
	}

	public override void PaintValidLine(Graphics g, int nScreenLine, int nPhysicalLine, int nStart, int nEnd, int y)
	{
		if (_control.Properties.BlockHighlight && _control.BlockHighlightVisible && _control.BlockStartLine >= 0 && _control.BlockStartPosition >= 0 && _control.BlockStartLength >= 0 && _control.BlockEndLine >= 0 && _control.BlockEndPosition >= 0 && _control.BlockEndLength >= 0 && _control.BlockStartLine < _control.Buffer.LineCount && _control.BlockEndLine < _control.Buffer.LineCount)
		{
			DrawBlockMarkOfLine(g, _control.BlockStartLine, _control.BlockStartPosition, _control.BlockStartLength, nStart, nEnd, y);
			DrawBlockMarkOfLine(g, _control.BlockEndLine, _control.BlockEndPosition, _control.BlockEndLength, nStart, nEnd, y);
		}
	}

	public override void PropertiesChanged()
	{
		if (_blockHighlightPen != null)
		{
			_blockHighlightPen.Dispose();
			_blockHighlightPen = null;
		}
		_blockHighlightPen = new Pen(_control.Properties.BlockHighlightColor);
	}
}
