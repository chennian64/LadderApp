using System;
using System.Drawing;
using System.Runtime.InteropServices;
using System.Windows.Forms;
using _3S.CoDeSys.ControlsContrib.Common;

namespace Inovance.InoPro.InoControls;

public class TextArea : UserControl, ITabExpander
{
	private SynEdControl _owner;

	private ExtensionManager _extensionMgr = new ExtensionManager();

	private LineBackground _lineBackground;

	private PaintSelection _paintSelection;

	private WrapGuide _wrapGuide;

	private WhitespaceExtension _whitespace;

	private IndentationGuideExtension _indentationGuide;

	private BlockHighlight _blockHighlight;

	private Mark _mark;

	private Brush _backBrush;

	private Brush _backBrushReadonly;

	private Brush _caretBrush;

	private Pen _caretPen;

	private Pen _dndCaretPen;

	private int _nCachedLineHeight = -1;

	private bool _bHandleDestroyed;

	private IntPtr _hIMC;

	private static bool? s_imeOpen;

	private static int conversion;

	private static int sentence;

	private static bool conversionOpen;

	private const int WM_IME_SETCONTEXT = 641;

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
			if (_lineBackground != null)
			{
				_lineBackground.Dispose();
				_lineBackground = null;
			}
			if (_paintSelection != null)
			{
				_paintSelection.Dispose();
				_paintSelection = null;
			}
			if (_wrapGuide != null)
			{
				_wrapGuide.Dispose();
				_wrapGuide = null;
			}
			if (_whitespace != null)
			{
				_whitespace.Dispose();
				_whitespace = null;
			}
			if (_indentationGuide != null)
			{
				_indentationGuide.Dispose();
				_indentationGuide = null;
			}
			if (_blockHighlight != null)
			{
				_blockHighlight.Dispose();
				_blockHighlight = null;
			}
			_lineBackground = new LineBackground(this);
			_paintSelection = new PaintSelection(this);
			_wrapGuide = new WrapGuide(this);
			_whitespace = new WhitespaceExtension(this);
			_indentationGuide = new IndentationGuideExtension(this);
			_blockHighlight = new BlockHighlight(this);
			_mark = new Mark(this);
			AddExtension(-50, _lineBackground);
			AddExtension(-30, _paintSelection);
			AddExtension(-20, _wrapGuide);
			AddExtension(-5, _whitespace);
			AddExtension(-5, _indentationGuide);
			AddExtension(100, _blockHighlight);
			AddExtension(-10, _mark);
			UpdateCachedGraphicObjects();
		}
	}

	public int LineHeight
	{
		get
		{
			if (!base.IsHandleCreated)
			{
				return 20;
			}
			if (_nCachedLineHeight < 0)
			{
				using Graphics graphics = CreateGraphics();
				_nCachedLineHeight = TextRenderer.GetHeight(graphics, _owner.Properties.SyntaxStyles[0].FontHandle) + 1;
			}
			return _nCachedLineHeight;
		}
	}

	[DllImport("Imm32.dll")]
	private static extern IntPtr ImmAssociateContext(IntPtr hWnd, IntPtr hIMC);

	[DllImport("Imm32.dll")]
	private static extern IntPtr ImmGetContext(IntPtr hWnd);

	[DllImport("imm32.dll")]
	[return: MarshalAs(UnmanagedType.Bool)]
	public static extern bool ImmGetOpenStatus(IntPtr himc);

	[DllImport("imm32.dll")]
	[return: MarshalAs(UnmanagedType.Bool)]
	public static extern bool ImmSetOpenStatus(IntPtr himc, bool b);

	[DllImport("imm32.dll")]
	public static extern bool ImmGetConversionStatus(IntPtr hIMC, ref int conversion, ref int sentence);

	[DllImport("imm32.dll")]
	public static extern bool ImmSetConversionStatus(IntPtr hIMC, int conversion, int sentence);

	public TextArea()
	{
		InitializeComponent();
		SetStyle(ControlStyles.AllPaintingInWmPaint, value: true);
		SetStyle(ControlStyles.DoubleBuffer, value: true);
		SetStyle(ControlStyles.UserPaint, value: true);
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

	public int GetNextTabStop(int x, int nTabOffset)
	{
		if (!base.IsHandleCreated)
		{
			return x;
		}
		return (x / _owner.TabWidth + 1) * _owner.TabWidth;
	}

	internal void Repaint()
	{
		Invalidate();
	}

	internal void Repaint(int x, int y, int nWidth, int nHeight)
	{
		Invalidate(new Rectangle(x, y, nWidth, nHeight));
	}

	protected override void Dispose(bool disposing)
	{
		if (_backBrush != null)
		{
			_backBrush.Dispose();
			_backBrush = null;
		}
		if (_backBrushReadonly != null)
		{
			_backBrushReadonly.Dispose();
			_backBrushReadonly = null;
		}
		if (_caretBrush != null)
		{
			_caretBrush.Dispose();
			_caretBrush = null;
		}
		if (_caretPen != null)
		{
			_caretPen.Dispose();
			_caretPen = null;
		}
		if (_dndCaretPen != null)
		{
			_dndCaretPen.Dispose();
			_dndCaretPen = null;
		}
		if (_lineBackground != null)
		{
			_lineBackground.Dispose();
			_lineBackground = null;
		}
		if (_paintSelection != null)
		{
			_paintSelection.Dispose();
			_paintSelection = null;
		}
		if (_wrapGuide != null)
		{
			_wrapGuide.Dispose();
			_wrapGuide = null;
		}
		if (_whitespace != null)
		{
			_whitespace.Dispose();
			_whitespace = null;
		}
		if (_indentationGuide != null)
		{
			_indentationGuide.Dispose();
			_indentationGuide = null;
		}
		if (_blockHighlight != null)
		{
			_blockHighlight.Dispose();
			_blockHighlight = null;
		}
		base.Dispose(disposing);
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
		if (m.Msg == 641 && m.WParam.ToInt64() == 1)
		{
			ImmAssociateContext(base.Handle, _hIMC);
		}
		if (_owner != null)
		{
			_owner.HandleWndProc(ref m);
		}
	}

	protected override void OnLostFocus(EventArgs e)
	{
		s_imeOpen = ImmGetOpenStatus(_hIMC);
		conversionOpen = ImmGetConversionStatus(_hIMC, ref conversion, ref sentence);
		base.OnLostFocus(e);
	}

	protected override void OnGotFocus(EventArgs e)
	{
		if (s_imeOpen.HasValue)
		{
			ImmSetOpenStatus(_hIMC, s_imeOpen.Value);
		}
		if (conversionOpen)
		{
			ImmSetConversionStatus(_hIMC, conversion, sentence);
		}
		base.OnGotFocus(e);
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

	protected override void OnPaint(PaintEventArgs e)
	{
		try
		{
			base.OnPaint(e);
			if (_owner == null)
			{
				return;
			}
			if (_owner.Buffer != null && _owner.Buffer.ReadOnly && _owner.PaintReadOnlyState)
			{
				e.Graphics.FillRectangle(_backBrushReadonly, e.ClipRectangle);
			}
			else
			{
				e.Graphics.FillRectangle(_backBrush, e.ClipRectangle);
			}
			int horizontalOffset = _owner.HorizontalOffset;
			int lineHeight = LineHeight;
			int num = e.ClipRectangle.Y / lineHeight;
			int num2 = (e.ClipRectangle.Y + e.ClipRectangle.Height - 1) / lineHeight;
			int num3 = e.ClipRectangle.Y - e.ClipRectangle.Y % lineHeight;
			_owner.ChunkCache.UpdateChunksUpTo(num2);
			try
			{
				bool flag = false;
				for (int i = num; i <= num2; i++)
				{
					if (i >= _owner.ChunkCache.LineInfo.Length)
					{
						continue;
					}
					LineInfo lineInfo = _owner.ChunkCache.LineInfo[i];
					if (lineInfo.ChunksValid)
					{
						lineInfo.Width = PaintLine(e.Graphics, _owner.Buffer, lineInfo, i, horizontalOffset, num3, lineHeight) - horizontalOffset;
						if (lineInfo.Width > _owner.MaxHorizontalScrollWidth)
						{
							flag = true;
						}
						num3 += lineHeight;
					}
				}
				if (_owner.Buffer.GetAndResetNextLineRequested())
				{
					int num4 = e.ClipRectangle.Y + e.ClipRectangle.Height;
					_owner.ChunkCache.InvalidateChunksFromScreenLine(num2 + 1);
					Repaint(0, num4, base.Width, base.Height - num4);
				}
				if (flag)
				{
					_owner.UpdateMaxHorizontalScrollWidth();
				}
			}
			catch (Exception)
			{
			}
		}
		catch
		{
		}
	}

	private void PaintCueText(Graphics g, int x, int y)
	{
		TextRenderer.Draw(g, x + 5, y, Alignment.Left, _owner.Properties.SyntaxStyles[Token.NULL].FontHandle, _owner.Properties.SingleLineCueTextColor, _owner.SingleLineCueText);
	}

	private int PaintLine(Graphics g, Buffer buffer, LineInfo lineInfo, int nScreenLine, int x, int y, int nHeight)
	{
		int physicalLine = lineInfo.PhysicalLine;
		if (physicalLine == -1)
		{
			_extensionMgr.PaintInvalidLine(g, nScreenLine, y);
		}
		else
		{
			int screenLineStartOffset = _owner.GetScreenLineStartOffset(nScreenLine);
			int screenLineEndOffset = _owner.GetScreenLineEndOffset(nScreenLine);
			_extensionMgr.PaintValidLine(g, nScreenLine, physicalLine, screenLineStartOffset, screenLineEndOffset, y);
			if (lineInfo.Chunks != null)
			{
				string lineText = buffer.GetLineText(physicalLine);
				x += Chunk.PaintChunkList(lineText, lineInfo.Chunks, g, x, y, nHeight, _owner.Properties.SyntaxStyles[Token.NULL].BackgroundColor);
			}
			else if (_owner.SingleLine && _owner.SingleLineCueText != string.Empty && (_owner.SingleLineCueEvenIfFocused || !base.ContainsFocus))
			{
				PaintCueText(g, x, y);
			}
			if (!lineInfo.LastSubregion)
			{
				TextRenderer.Draw(g, Math.Max(x, _owner.HorizontalOffset + _owner.WrapMargin + _owner.CharWidth), y, Alignment.Left, _owner.Properties.SyntaxStyles[Token.NULL].FontHandle, _owner.Properties.EolMarkerColor, ":");
				x += _owner.CharWidth;
			}
			else if (_lineBackground.CollapsedFold)
			{
				int num = _owner.FoldVisibilityManager.GetNextVisibleLine(physicalLine);
				if (num == -1)
				{
					num = buffer.LineCount;
				}
				SyntaxStyle foldLineStyle = _owner.Properties.FoldLineStyle;
				int num2 = num - physicalLine - 1;
				string stText = $" [{num2} lines]";
				int num3 = TextRenderer.GetWidth(g, foldLineStyle.FontHandle, stText);
				TextRenderer.Draw(g, x, y, Alignment.Left, foldLineStyle.FontHandle, foldLineStyle.ForegroundColor, stText);
				x += num3;
			}
			else if (_owner.Properties.EolMarkers)
			{
				TextRenderer.Draw(g, x, y, Alignment.Left, _owner.Properties.SyntaxStyles[Token.NULL].FontHandle, _owner.Properties.EolMarkerColor, ".");
				x += _owner.CharWidth;
			}
			if (_owner.DndCaretPosition >= 0)
			{
				PaintDndCaret(g, physicalLine, screenLineStartOffset, screenLineEndOffset, y, _lineBackground.BackgroundColor);
			}
			else
			{
				PaintCaret(g, physicalLine, screenLineStartOffset, screenLineEndOffset, y, _lineBackground.BackgroundColor);
			}
		}
		return x;
	}

	private void PaintCaret(Graphics g, int nPhysicalLine, int nStart, int nEnd, int y, Color backgroundColor)
	{
		if (!_owner.CaretVisible)
		{
			return;
		}
		int caretPosition = _owner.CaretPosition;
		if (caretPosition < nStart || caretPosition >= nEnd)
		{
			return;
		}
		int nOffset = caretPosition - _owner.Buffer.GetLineStartOffset(nPhysicalLine);
		int num = ((Point)_owner.OffsetToXY(nPhysicalLine, nOffset)).X;
		int lineHeight = LineHeight;
		if (_owner.Properties.BlockCaret)
		{
			if (_owner.Overwrite)
			{
				g.FillRectangle(_caretBrush, num, y + lineHeight - lineHeight / 3, _owner.CharWidth, lineHeight / 3);
			}
			else
			{
				g.FillRectangle(_caretBrush, num, y, _owner.CharWidth, lineHeight);
			}
		}
		else if (_owner.Overwrite)
		{
			g.DrawLine(_caretPen, num, y + lineHeight - 1, num + _owner.CharWidth, y + lineHeight - 1);
		}
		else
		{
			g.DrawLine(_caretPen, num, y, num, y + lineHeight - 1);
		}
	}

	private void PaintDndCaret(Graphics g, int nPhysicalLine, int nStart, int nEnd, int y, Color backgroundColor)
	{
		int dndCaretPosition = _owner.DndCaretPosition;
		if (dndCaretPosition >= nStart && dndCaretPosition < nEnd)
		{
			int nOffset = dndCaretPosition - _owner.Buffer.GetLineStartOffset(nPhysicalLine);
			int num = ((Point)_owner.OffsetToXY(nPhysicalLine, nOffset)).X;
			int lineHeight = LineHeight;
			g.DrawLine(_dndCaretPen, num, y, num, y + lineHeight - 1);
		}
	}

	internal void PropertiesChanged()
	{
		if (!_bHandleDestroyed)
		{
			_nCachedLineHeight = -1;
			UpdateCachedGraphicObjects();
			TextAreaExtension[] extensions = Extensions;
			for (int i = 0; i < extensions.Length; i++)
			{
				extensions[i].PropertiesChanged();
			}
			if (_owner != null && _owner.IsHandleCreated)
			{
				_owner.RecalculateVisibleLines();
			}
			Repaint();
		}
	}

	private void UpdateCachedGraphicObjects()
	{
		if (_backBrush != null)
		{
			_backBrush.Dispose();
			_backBrush = null;
		}
		if (_backBrushReadonly != null)
		{
			_backBrushReadonly.Dispose();
			_backBrushReadonly = null;
		}
		if (_caretBrush != null)
		{
			_caretBrush.Dispose();
			_caretBrush = null;
		}
		if (_caretPen != null)
		{
			_caretPen.Dispose();
			_caretPen = null;
		}
		if (_dndCaretPen != null)
		{
			_dndCaretPen.Dispose();
			_dndCaretPen = null;
		}
		_backBrush = new SolidBrush(_owner.Properties.SyntaxStyles[Token.NULL].BackgroundColor);
		_backBrushReadonly = new SolidBrush(ColorHelper.CalculateColor(SystemColors.Control, SystemColors.Window, 192));
		_caretBrush = new SolidBrush(_owner.Properties.CaretColor);
		_caretPen = new Pen(_owner.Properties.CaretColor, 2f);
		_dndCaretPen = new Pen(ControlPaint.Light(_owner.Properties.CaretColor), 2f);
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
		_hIMC = ImmGetContext(base.Handle);
		if (s_imeOpen.HasValue)
		{
			ImmSetOpenStatus(_hIMC, s_imeOpen.Value);
			if (conversionOpen)
			{
				ImmSetConversionStatus(_hIMC, conversion, sentence);
			}
		}
	}

	protected override void OnHandleDestroyed(EventArgs e)
	{
		_bHandleDestroyed = true;
		base.OnHandleDestroyed(e);
	}

	private void InitializeComponent()
	{
		this.Cursor = System.Windows.Forms.Cursors.IBeam;
		this.Font = new System.Drawing.Font("Courier New", 8.25f, System.Drawing.FontStyle.Regular, System.Drawing.GraphicsUnit.Point, 0);
		base.Name = "TextArea";
	}
}
