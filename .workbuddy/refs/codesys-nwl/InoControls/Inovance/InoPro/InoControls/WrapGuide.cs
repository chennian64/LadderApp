using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public class WrapGuide : TextAreaExtension, IDisposable
{
	private bool _bDisposed;

	private SynEdControl _control;

	private TextArea _textArea;

	private Pen _wrapGuidePen;

	public WrapGuide(TextArea textArea)
	{
		_textArea = textArea;
		_control = _textArea.Owner;
		_wrapGuidePen = new Pen(_control.Properties.WrapGuideColor);
	}

	public void Dispose()
	{
		Dispose(bDisposing: true);
		GC.SuppressFinalize(this);
	}

	protected virtual void Dispose(bool bDisposing)
	{
		if (!_bDisposed && _wrapGuidePen != null)
		{
			_wrapGuidePen.Dispose();
			_wrapGuidePen = null;
		}
		_bDisposed = true;
	}

	~WrapGuide()
	{
		Dispose(bDisposing: false);
	}

	public override string GetToolTipText(int x, int y)
	{
		if (!_control.WrapToWidth && _control.WrapMargin != 0 && _control.Properties.WrapGuide)
		{
			int num = _control.HorizontalOffset + _control.WrapMargin;
			if (Math.Abs(x - num) < 5)
			{
				return _control.Properties.MaxLineLength.ToString();
			}
		}
		return null;
	}

	public override void PaintInvalidLine(Graphics g, int nScreenLine, int y)
	{
		if (!_control.WrapToWidth && _control.WrapMargin != 0 && _control.Properties.WrapGuide)
		{
			int num = _control.HorizontalOffset + _control.WrapMargin;
			g.DrawLine(_wrapGuidePen, num, y, num, y + _textArea.LineHeight);
		}
	}

	public override void PaintValidLine(Graphics g, int nScreenLine, int nPhysicalLine, int nStart, int nEnd, int y)
	{
		PaintInvalidLine(g, nScreenLine, y);
	}

	public override void PropertiesChanged()
	{
		if (_wrapGuidePen != null)
		{
			_wrapGuidePen.Dispose();
			_wrapGuidePen = null;
		}
		_wrapGuidePen = new Pen(_control.Properties.WrapGuideColor);
	}
}
