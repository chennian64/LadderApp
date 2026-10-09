using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class LineBackground : TextAreaExtension, IDisposable
{
	private Brush _backgroundBrush;

	private Color _backgroundColor;

	private bool _bCollapsedFold;

	private bool _bDisposed;

	private SynEdControl _control;

	private Brush _lineHighlightBrush;

	private TextArea _textArea;

	public Color BackgroundColor => _backgroundColor;

	public bool CollapsedFold => _bCollapsedFold;

	public LineBackground(TextArea textArea)
	{
		_textArea = textArea;
		_control = _textArea.Owner;
		UpdateCachedGraphicObjects();
	}

	public void Dispose()
	{
		Dispose(bDisposing: true);
		GC.SuppressFinalize(this);
	}

	protected virtual void Dispose(bool bDisposing)
	{
		if (!_bDisposed)
		{
			if (_lineHighlightBrush != null)
			{
				_lineHighlightBrush.Dispose();
				_lineHighlightBrush = null;
			}
			if (_backgroundBrush != null)
			{
				_backgroundBrush.Dispose();
				_backgroundBrush = null;
			}
		}
		_bDisposed = true;
	}

	~LineBackground()
	{
		Dispose(bDisposing: false);
	}

	public override void PaintValidLine(Graphics g, int nScreenLine, int nPhysicalLine, int nStart, int nEnd, int y)
	{
		Buffer buffer = _control.Buffer;
		_bCollapsedFold = nPhysicalLine < buffer.LineCount - 1 && buffer.IsFoldStart(nPhysicalLine) && !_control.FoldVisibilityManager.IsLineVisible(nPhysicalLine + 1);
		int caretPosition = _control.CaretPosition;
		int num;
		Brush brush;
		if (_control.Properties.LineHighlight && caretPosition >= nStart && caretPosition < nEnd && _control.Selection.Length == 0)
		{
			num = (_control.ContainsFocus ? 1 : 0);
			if (num != 0)
			{
				_backgroundColor = _control.Properties.LineHighlightColor;
				brush = _lineHighlightBrush;
				goto IL_0108;
			}
		}
		else
		{
			num = 0;
		}
		if (_bCollapsedFold)
		{
			_backgroundColor = _control.Properties.FoldLineStyle.BackgroundColor;
			brush = _control.Properties.FoldLineStyle.BackgroundBrush;
		}
		else
		{
			_backgroundColor = _control.Properties.SyntaxStyles[Token.NULL].BackgroundColor;
			brush = _backgroundBrush;
		}
		goto IL_0108;
		IL_0108:
		if (num != 0 || _bCollapsedFold)
		{
			g.FillRectangle(brush, 0, y, _textArea.Width, _textArea.LineHeight);
		}
	}

	public override void PropertiesChanged()
	{
		UpdateCachedGraphicObjects();
	}

	private void UpdateCachedGraphicObjects()
	{
		if (_lineHighlightBrush != null)
		{
			_lineHighlightBrush.Dispose();
			_lineHighlightBrush = null;
		}
		if (_backgroundBrush != null)
		{
			_backgroundBrush.Dispose();
			_backgroundBrush = null;
		}
		_lineHighlightBrush = new SolidBrush(_control.Properties.LineHighlightColor);
		_backgroundBrush = new SolidBrush(_control.Properties.SyntaxStyles[Token.NULL].BackgroundColor);
	}
}
