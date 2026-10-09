using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.PInvoke;

namespace Inovance.InoPro.InoControls;

public class Margin : UserControl, IDisposable
{
	private SynEdControl _owner;

	private ExtensionManager _extensionMgr = new ExtensionManager();

	private bool _bDisposed;

	private bool _bHandleDestroyed;

	private Brush _backBrush;

	private Brush _marinExtensionBackBrush;

	private Pen _blockHighlightPen;

	private Pen _forePen;

	private Pen _focusBorderPen;

	private Pen _noFocusBorderPen;

	private IntPtr _fontHandle;

	private const int EXTENSION_SIZE = 16;

	private const float FOLD_MARKER_START_PAINT_POS = 2f;

	private const int FOLD_MARKER_PAINT_WIDTH = 8;

	private const int LINE_WIDTH = 1;

	private const int BRACKET_RAISED_WIDTH = 5;

	private const int BORDER_LINE_AREA_WIDTH = 14;

	private ToolTip _toolTip;

	private IContainer components;

	public int WidthWithoutLineNo => BordLineAreaWidth + ExtensionAreaWidth;

	public int TotalWidth
	{
		get
		{
			if (!base.IsHandleCreated)
			{
				return 10;
			}
			using Graphics graphics = CreateGraphics();
			return WidthWithoutLineNo + TextRenderer.GetWidth(graphics, _fontHandle, "12345");
		}
	}

	public int ExtensionAreaWidth => (int)(16f * _owner.ZoomFactor);

	public int BordLineAreaWidth => (int)(14f * _owner.ZoomFactor);

	public TextAreaExtension[] Extensions => _extensionMgr.Extensions;

	internal SynEdControl Owner
	{
		get
		{
			return _owner;
		}
		set
		{
			_owner = value;
			UpdateCachedGraphicObjects();
		}
	}

	public Margin()
	{
		InitializeComponent();
		base.TabStop = false;
		SetStyle(ControlStyles.AllPaintingInWmPaint, value: true);
		SetStyle(ControlStyles.DoubleBuffer, value: true);
		SetStyle(ControlStyles.UserPaint, value: true);
	}

	public void Repaint()
	{
		Invalidate();
	}

	public void Repaint(int x, int y, int nWidth, int nHeight)
	{
		Invalidate(new Rectangle(x, y, nWidth, nHeight));
	}

	public bool IsInLineNoArea(int x)
	{
		if (x > ExtensionAreaWidth)
		{
			return x < base.Width - BordLineAreaWidth;
		}
		return false;
	}

	public void AddExtension(TextAreaExtension extension)
	{
		_extensionMgr.AddExtension(0, extension);
		Repaint();
	}

	public void AddExtension(int nLayer, TextAreaExtension extension)
	{
		_extensionMgr.AddExtension(nLayer, extension);
		Repaint();
	}

	public void RemoveExtension(TextAreaExtension extension)
	{
		_extensionMgr.RemoveExtension(extension);
		Repaint();
	}

	public string GetToolTipText(MouseEventArgs e)
	{
		return _extensionMgr.GetToolTipText(e.X, e.Y);
	}

	protected override void Dispose(bool bDisposing)
	{
		if (!_bDisposed)
		{
			if (bDisposing && components != null)
			{
				components.Dispose();
			}
			if (_toolTip != null)
			{
				_toolTip.Dispose();
				_toolTip = null;
			}
			DisposeGDIObjects();
			base.Dispose(bDisposing);
		}
		_bDisposed = true;
	}

	protected override void OnKeyDown(KeyEventArgs e)
	{
		base.OnKeyDown(e);
		if (_owner != null && !base.IsDisposed)
		{
			_owner.HandleKeyDown(e);
		}
	}

	protected override void OnKeyPress(KeyPressEventArgs e)
	{
		base.OnKeyPress(e);
		if (_owner != null && !base.IsDisposed)
		{
			_owner.HandleKeyPress(e);
		}
	}

	protected override void WndProc(ref Message m)
	{
		base.WndProc(ref m);
		if (_owner != null)
		{
			_owner.HandleWndProc(ref m);
		}
	}

	protected override bool IsInputChar(char c)
	{
		return true;
	}

	protected override bool IsInputKey(Keys key)
	{
		switch (key)
		{
		case Keys.Tab:
		case Keys.Tab | Keys.Shift:
			if (_owner != null)
			{
				return _owner.AcceptsTab;
			}
			return true;
		case Keys.Return:
		case Keys.Return | Keys.Shift:
			if (_owner != null)
			{
				return _owner.AcceptsEnter;
			}
			return true;
		case Keys.Escape:
		case Keys.Escape | Keys.Shift:
			if (_owner != null)
			{
				return _owner.AcceptsEscape;
			}
			return true;
		default:
			return true;
		}
	}

	protected override void OnSizeChanged(EventArgs e)
	{
		base.OnSizeChanged(e);
		if (_owner != null && _owner.IsHandleCreated && !_owner.DuringUpdateScrollBars)
		{
			_owner.RecalculateVisibleLines();
			_owner.RecalculateLastPhysicalLine();
			_owner.PropertiesChanged();
			_owner.SetScrollBarsInitialized();
		}
	}

	private int GetBorderLineXPos()
	{
		return base.Width - BordLineAreaWidth / 2;
	}

	protected override void OnPaint(PaintEventArgs e)
	{
		try
		{
			base.OnPaint(e);
			if (_owner == null)
			{
				return;
			}
			int lineHeight = _owner.TextArea.LineHeight;
			int num = (e.ClipRectangle.Y + e.ClipRectangle.Height - 1) / lineHeight;
			_owner.ChunkCache.UpdateChunksUpTo(num);
			e.Graphics.FillRectangle(_backBrush, e.ClipRectangle);
			e.Graphics.FillRectangle(_marinExtensionBackBrush, GetExtensionAreaStart(), 0, ExtensionAreaWidth, base.Height);
			if (_owner.Properties.ShowMarginLine)
			{
				int borderLineXPos = GetBorderLineXPos();
				if (_owner.ContainsFocus)
				{
					e.Graphics.DrawLine(_focusBorderPen, borderLineXPos, 0, borderLineXPos, base.Height);
				}
				else
				{
					e.Graphics.DrawLine(_noFocusBorderPen, borderLineXPos, 0, borderLineXPos, base.Height);
				}
			}
			int num2 = e.ClipRectangle.Y / lineHeight;
			int num3 = e.ClipRectangle.Y - e.ClipRectangle.Y % lineHeight;
			for (int i = num2; i <= num; i++)
			{
				PaintLine(e.Graphics, i, num3);
				num3 += lineHeight;
			}
		}
		catch
		{
		}
	}

	private int GetExtensionAreaStart()
	{
		return 0;
	}

	private int GetExtensionAreaEnd()
	{
		return ExtensionAreaWidth;
	}

	private void PaintBlockHightlight(Graphics g, int y, int nPhysicalLine, int blockStartLine, int blockEndLine, bool isFoldStart)
	{
		int lineHeight = _owner.TextArea.LineHeight;
		int borderLineXPos = GetBorderLineXPos();
		if (nPhysicalLine == blockStartLine)
		{
			int y2 = y + lineHeight / 2;
			g.DrawLine(_blockHighlightPen, borderLineXPos, y2, borderLineXPos, y + lineHeight);
		}
		else if (nPhysicalLine == blockEndLine)
		{
			DrawRaisedLine(g, y, lineHeight, _blockHighlightPen, borderLineXPos);
		}
		else if (nPhysicalLine > blockStartLine && nPhysicalLine < blockEndLine)
		{
			g.DrawLine(_blockHighlightPen, borderLineXPos, y, borderLineXPos, y + lineHeight);
		}
		if (isFoldStart)
		{
			DrawFoldMark(g, y, _blockHighlightPen, nPhysicalLine);
		}
	}

	private void DrawFoldMark(Graphics g, int y, Pen drawPen, int nPhysicalLine)
	{
		int lineHeight = _owner.TextArea.LineHeight;
		int foldStartXPos = GetFoldStartXPos();
		float num = 8f * _owner.ZoomFactor;
		RectangleF rect = new RectangleF(foldStartXPos, (float)y + ((float)lineHeight - num) / 2f, num, num);
		g.FillRectangle(_backBrush, rect);
		g.DrawRectangle(drawPen, rect.Left, rect.Top, rect.Width, rect.Height);
		float num2 = (rect.Top + rect.Bottom) / 2f;
		g.DrawLine(drawPen, rect.Left + 2f, num2, rect.Right - 2f, num2);
		float num3 = (float)foldStartXPos + num / 2f;
		if (!_owner.FoldVisibilityManager.IsLineVisible(nPhysicalLine + 1))
		{
			g.DrawLine(drawPen, num3, num2 - num / 2f + 2f, num3, num2 + num / 2f - 2f);
		}
		g.DrawLine(drawPen, num3, num2 + num / 2f, num3, y + lineHeight);
	}

	private void DrawRaisedLine(Graphics g, int y, int nLineHeight, Pen drawPen, int borderLineXPos)
	{
		int num = y + nLineHeight - 1;
		g.DrawLine(drawPen, borderLineXPos, y, borderLineXPos, num);
		g.DrawLine(drawPen, borderLineXPos, num, borderLineXPos + 5, num);
	}

	private bool IsFoldStart(int nPhysicalLine, Buffer buffer)
	{
		if (nPhysicalLine != buffer.LineCount - 1)
		{
			return buffer.IsFoldStart(nPhysicalLine);
		}
		return false;
	}

	private void PaintFolding(Graphics g, int y, int nPhysicalLine)
	{
		Buffer buffer = _owner.Buffer;
		int lineHeight = _owner.TextArea.LineHeight;
		Pen pen = null;
		pen = ((!_owner.ContainsFocus) ? _noFocusBorderPen : _focusBorderPen);
		int borderLineXPos = GetBorderLineXPos();
		if (IsFoldStart(nPhysicalLine, buffer))
		{
			if (buffer.GetFoldLevel(nPhysicalLine) != 0)
			{
				g.DrawLine(pen, borderLineXPos, y, borderLineXPos, y + lineHeight);
			}
			DrawFoldMark(g, y, pen, nPhysicalLine);
			return;
		}
		int num = ((nPhysicalLine >= 1) ? buffer.GetFoldLevel(nPhysicalLine - 1) : 0);
		int foldLevel = buffer.GetFoldLevel(nPhysicalLine);
		if (foldLevel < num)
		{
			DrawRaisedLine(g, y, lineHeight, pen, borderLineXPos);
		}
		else if (foldLevel > num || (foldLevel == num && num != 0))
		{
			g.DrawLine(pen, borderLineXPos, y, borderLineXPos, y + lineHeight);
		}
	}

	private void PaintLine(Graphics g, int nLine, int y)
	{
		if (nLine >= _owner.ChunkCache.LineInfo.Length)
		{
			return;
		}
		Buffer buffer = _owner.Buffer;
		_ = _owner.TextArea.LineHeight;
		LineInfo lineInfo = _owner.ChunkCache.LineInfo[nLine];
		if (!lineInfo.ChunksValid)
		{
			return;
		}
		int physicalLine = lineInfo.PhysicalLine;
		if (physicalLine != -1)
		{
			GetExtensionAreaStart();
			int extensionAreaEnd = GetExtensionAreaEnd();
			_extensionMgr.PaintValidLine(g, nLine, physicalLine, GetExtensionAreaStart(), extensionAreaEnd, y);
		}
		else
		{
			_extensionMgr.PaintInvalidLine(g, nLine, y);
		}
		if (physicalLine != -1)
		{
			if (lineInfo.FirstSubregion)
			{
				PaintFolding(g, y, physicalLine);
			}
			int blockStartLine = _owner.BlockStartLine;
			int blockEndLine = _owner.BlockEndLine;
			if (_owner.Properties.MarginBlockHighlight && _owner.BlockHighlightVisible && physicalLine >= blockStartLine && physicalLine <= blockEndLine && blockStartLine != blockEndLine)
			{
				PaintBlockHightlight(g, y, physicalLine, blockStartLine, blockEndLine, lineInfo.FirstSubregion && IsFoldStart(physicalLine, buffer));
			}
			if (lineInfo.FirstSubregion && _owner.Properties.MarginLineNumbers)
			{
				string stText = (physicalLine + 1).ToString();
				Alignment alignment = Alignment.Right;
				int num = alignment switch
				{
					Alignment.Left => 0, 
					Alignment.Center => (TotalWidth - WidthWithoutLineNo) / 2, 
					_ => TotalWidth - WidthWithoutLineNo - 1, 
				};
				bool flag = _owner.Properties.MarginHighlightCurrentLine && _owner.Selection.Length == 0;
				TextRenderer.Draw(g, ExtensionAreaWidth + num, y, alignment, _fontHandle, (physicalLine != _owner.CaretLine || !flag) ? _owner.Properties.MarginForegroundColor : _owner.Properties.MarginHighlightColor, stText);
			}
		}
	}

	private int GetFoldStartXPos()
	{
		return GetBorderLineXPos() - (int)(8f * _owner.ZoomFactor) / 2;
	}

	protected override void OnHandleDestroyed(EventArgs e)
	{
		_bHandleDestroyed = true;
		base.OnHandleDestroyed(e);
	}

	internal void PropertiesChanged()
	{
		if (base.IsHandleCreated && !_bHandleDestroyed)
		{
			UpdateCachedGraphicObjects();
			TextAreaExtension[] extensions = Extensions;
			for (int i = 0; i < extensions.Length; i++)
			{
				extensions[i].PropertiesChanged();
			}
			Repaint();
		}
	}

	internal void ZoomFactorChanged()
	{
		if (base.IsHandleCreated && !_bHandleDestroyed)
		{
			UpdateCachedGraphicObjects();
		}
	}

	private void DisposeGDIObjects()
	{
		if (_backBrush != null)
		{
			_backBrush.Dispose();
			_backBrush = null;
		}
		if (_marinExtensionBackBrush != null)
		{
			_marinExtensionBackBrush.Dispose();
			_marinExtensionBackBrush = null;
		}
		if (_blockHighlightPen != null)
		{
			_blockHighlightPen.Dispose();
			_blockHighlightPen = null;
		}
		if (_forePen != null)
		{
			_forePen.Dispose();
			_forePen = null;
		}
		if (_focusBorderPen != null)
		{
			_focusBorderPen.Dispose();
			_focusBorderPen = null;
		}
		if (_noFocusBorderPen != null)
		{
			_noFocusBorderPen.Dispose();
			_noFocusBorderPen = null;
		}
		if (_fontHandle != IntPtr.Zero)
		{
			Gdi32.DeleteObject(_fontHandle);
			_fontHandle = IntPtr.Zero;
		}
	}

	private void UpdateCachedGraphicObjects()
	{
		DisposeGDIObjects();
		_backBrush = new SolidBrush(_owner.Properties.MarginBackgroundColor);
		_marinExtensionBackBrush = new SolidBrush(_owner.Properties.MarginExtensionBackgroundColor);
		_blockHighlightPen = new Pen(_owner.Properties.MarginBlockHighlightColor);
		_forePen = new Pen(_owner.Properties.MarginForegroundColor, 1f);
		_focusBorderPen = new Pen(_owner.Properties.MarginFocusBorderColor, 1f);
		_noFocusBorderPen = new Pen(_owner.Properties.MarginNoFocusBorderColor, 1f);
		Font font = new Font(_owner.Properties.MarginFont, _owner.Properties.ZoomedMarginFontSize, _owner.Properties.MarginFontStyle);
		_fontHandle = font.ToHfont();
	}

	internal bool IsInFoldArea(int x)
	{
		if (x >= base.Width - BordLineAreaWidth)
		{
			return x <= base.Width;
		}
		return false;
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
		this._toolTip = new System.Windows.Forms.ToolTip(this.components);
		this.Font = new System.Drawing.Font("Courier New", 8.25f, System.Drawing.FontStyle.Regular, System.Drawing.GraphicsUnit.Point, 0);
		base.Name = "Margin";
	}
}
