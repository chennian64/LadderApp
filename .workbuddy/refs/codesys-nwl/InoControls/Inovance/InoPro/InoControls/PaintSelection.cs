using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class PaintSelection : TextAreaExtension, IDisposable
{
	private bool _bDisposed;

	private TextArea _textArea;

	private SynEdControl _control;

	private Brush _selectionBrush;

	private Brush _inactiveSelectionBrush;

	public PaintSelection(TextArea textArea)
	{
		_textArea = textArea;
		_control = _textArea.Owner;
		_selectionBrush = new SolidBrush(_control.Properties.SelectionColor);
		_inactiveSelectionBrush = new SolidBrush(_control.Properties.InactiveSelectionColor);
	}

	public override void PaintValidLine(Graphics g, int nScreenLine, int nPhysicalLine, int nStart, int nEnd, int y)
	{
		if (_control.Selection.Length != 0)
		{
			for (int num = _control.Selection.Length - 1; num >= 0; num--)
			{
				Paint(g, nScreenLine, nPhysicalLine, nStart, nEnd, y, _control.Selection[num]);
			}
		}
	}

	public override void PropertiesChanged()
	{
		if (_selectionBrush != null)
		{
			_selectionBrush.Dispose();
			_selectionBrush = null;
		}
		if (_inactiveSelectionBrush != null)
		{
			_inactiveSelectionBrush.Dispose();
			_inactiveSelectionBrush = null;
		}
		_selectionBrush = new SolidBrush(_control.Properties.SelectionColor);
		_inactiveSelectionBrush = new SolidBrush(_control.Properties.InactiveSelectionColor);
	}

	private void Paint(Graphics g, int nScreenLine, int nPhysicalLine, int nStart, int nEnd, int y, Selection s)
	{
		if (nEnd <= s.Start || nStart > s.End)
		{
			return;
		}
		int num = _control.FindScreenLineByOffset(s.Start);
		int num2 = _control.FindScreenLineByOffset(s.End);
		Buffer buffer = _control.Buffer;
		int lineStartOffset = buffer.GetLineStartOffset(nPhysicalLine);
		int num4;
		int num6;
		if (s is RectSelection)
		{
			nStart -= lineStartOffset;
			nEnd -= lineStartOffset;
			RectSelection obj = (RectSelection)s;
			int startColumn = obj.GetStartColumn(buffer);
			int endColumn = obj.GetEndColumn(buffer);
			int lineLength = buffer.GetLineLength(nPhysicalLine);
			int nTotalVirtualWidth;
			int num3 = buffer.FindOffsetByVirtualColumn(nPhysicalLine, startColumn, out nTotalVirtualWidth);
			if (num3 == -1)
			{
				num4 = (startColumn - nTotalVirtualWidth) * _control.CharWidth;
				num3 = lineLength;
			}
			else
			{
				num4 = 0;
			}
			int num5 = buffer.FindOffsetByVirtualColumn(nPhysicalLine, endColumn, out nTotalVirtualWidth);
			if (num5 == -1)
			{
				num6 = (endColumn - nTotalVirtualWidth) * _control.CharWidth;
				num5 = lineLength;
			}
			else
			{
				num6 = 0;
			}
			if (nEnd <= num3 || nStart > num5)
			{
				return;
			}
			num4 = ((num3 >= nStart) ? (num4 + ((Point)_control.OffsetToXY(nPhysicalLine, num3)).X) : 0);
			num6 = ((num5 > nEnd) ? _textArea.Width : (num6 + ((Point)_control.OffsetToXY(nPhysicalLine, num5)).X));
		}
		else if (num == num2 && num != -1)
		{
			num4 = ((Point)_control.OffsetToXY(nPhysicalLine, s.Start - lineStartOffset)).X;
			num6 = ((Point)_control.OffsetToXY(nPhysicalLine, s.End - lineStartOffset)).X;
		}
		else if (nScreenLine == num)
		{
			num4 = ((Point)_control.OffsetToXY(nPhysicalLine, s.Start - lineStartOffset)).X;
			num6 = _textArea.Width;
		}
		else if (nScreenLine == num2)
		{
			num4 = ((Point)_control.OffsetToXY(nPhysicalLine, 0)).X;
			num6 = ((Point)_control.OffsetToXY(nPhysicalLine, s.End - lineStartOffset)).X;
		}
		else
		{
			num4 = ((Point)_control.OffsetToXY(nPhysicalLine, 0)).X;
			num6 = _textArea.Width;
		}
		if (num4 < 0)
		{
			num4 = 0;
		}
		if (num6 < 0)
		{
			num6 = 0;
		}
		if (s is RectSelection && num4 == num6)
		{
			num6++;
		}
		g.FillRectangle(_control.ContainsFocus ? _selectionBrush : _inactiveSelectionBrush, num4, y, num6 - num4, _textArea.LineHeight);
	}

	public void Dispose()
	{
		Dispose(bDisposing: true);
		GC.SuppressFinalize(this);
	}

	~PaintSelection()
	{
		Dispose(bDisposing: false);
	}

	protected virtual void Dispose(bool bDisposing)
	{
		if (!_bDisposed)
		{
			if (_selectionBrush != null)
			{
				_selectionBrush.Dispose();
				_selectionBrush = null;
			}
			if (_inactiveSelectionBrush != null)
			{
				_inactiveSelectionBrush.Dispose();
				_inactiveSelectionBrush = null;
			}
		}
		_bDisposed = true;
	}
}
