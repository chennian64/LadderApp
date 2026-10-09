using System;
using System.Drawing;
using _3S.CoDeSys.ControlsContrib.Common;

namespace Inovance.InoPro.InoControls;

public class Properties : IDisposable
{
	private SynEdControl _synEdControl;

	private int _nTabSize = 4;

	private int _nIndentSize = 4;

	private bool _bNoTabs;

	private int _nUndoCount = 100;

	private Wrap _wrap;

	private int _nMaxLineLength;

	private string _stWordBreakChars = string.Empty;

	private Folding _folding = Folding.Indent;

	private string _stFont = FontFamily.GenericMonospace.Name;

	private float _fFontSize = 8.25f;

	private Color _backgroundColor = Color.FromArgb(255, 255, 255);

	private Color _foregroundColor = Color.FromArgb(0, 0, 0);

	private bool _bLineHighlight = true;

	private Color _lineHighlightColor = Color.FromArgb(255, 255, 224);

	private bool _bBlockHighlight = true;

	private Color _blockHighlightColor = Color.FromArgb(0, 0, 0);

	private bool _bEolMarkers;

	private Color _eolMarkerColor = Color.FromArgb(0, 153, 153);

	private bool _bWrapGuide = true;

	private Color _wrapGuideColor = Color.FromArgb(128, 128, 255);

	private Color _caretColor = Color.FromArgb(0, 0, 0);

	private Color _selectionColor = Color.FromArgb(204, 204, 255);

	private Color _inactiveSelectionColor = ColorHelper.CalculateColor(SystemColors.Control, SystemColors.Window, 255);

	private bool _bCaretBlink = true;

	private bool _bBlockCaret;

	private int _nElectricBorders;

	private Color _marginBackgroundColor = Color.FromArgb(255, 255, 255);

	private Color _marginExtensionBackgroudColor = Color.FromArgb(230, 230, 230);

	private Color _marginForegroundColor = Color.FromArgb(0, 160, 160);

	private Color _marginHighlightColor = Color.FromArgb(0, 0, 102);

	private Color _marginHighlightIntervalColor = Color.FromArgb(0, 0, 153);

	private Color _marginCurrentLineColor = Color.FromArgb(208, 64, 64);

	private bool _bMarginBlockHighlight = true;

	private Color _marginBlockHighlightColor = Color.FromArgb(102, 102, 153);

	private Color _marginFocusBorderColor = Color.FromArgb(0, 160, 160);

	private Color _marginNoFocusBorderColor = Color.FromArgb(204, 204, 204);

	private Color _marginFoldColor = Color.FromArgb(102, 102, 153);

	private Color _singleLineCueTextColor = Color.Gray;

	private string _stMarginFont = FontFamily.GenericMonospace.Name;

	private float _fMarginFontSize = 8.25f;

	private FontStyle _marginFontStyle;

	private bool _bMarginLineNumbers = true;

	private bool _showMarginLine;

	private bool _bMarginHighlightCurrentLine = true;

	private ClickAction _marginClickAction = ClickAction.ToggleFold;

	private ClickAction _marginShiftClickAction = ClickAction.SelectFold;

	private ClickAction _marginControlClickAction = ClickAction.ToggleFoldFully;

	private ClickAction _marginAltClickAction;

	private SyntaxStyle _foldLineStyle;

	private SyntaxStyle[] _syntaxStyles;

	private bool _viewWhitespace;

	private bool _viewIndentationGuides;

	internal SynEdControl SynEdControl
	{
		get
		{
			return _synEdControl;
		}
		set
		{
			_synEdControl = value;
		}
	}

	public int TabSize
	{
		get
		{
			return _nTabSize;
		}
		set
		{
			if (value < 1)
			{
				throw new ArgumentOutOfRangeException();
			}
			if (value != _nTabSize)
			{
				_nTabSize = value;
				FirePropertyChanged(Property.TabSize);
			}
		}
	}

	public int IndentSize
	{
		get
		{
			return _nIndentSize;
		}
		set
		{
			if (value < 1)
			{
				throw new ArgumentOutOfRangeException();
			}
			if (value != _nIndentSize)
			{
				_nIndentSize = value;
				FirePropertyChanged(Property.IndentSize);
			}
		}
	}

	public bool NoTabs
	{
		get
		{
			return _bNoTabs;
		}
		set
		{
			if (value != _bNoTabs)
			{
				_bNoTabs = value;
				FirePropertyChanged(Property.NoTabs);
			}
		}
	}

	public int UndoCount
	{
		get
		{
			return _nUndoCount;
		}
		set
		{
			if (value < 1)
			{
				throw new ArgumentOutOfRangeException();
			}
			if (value != _nUndoCount)
			{
				_nUndoCount = value;
				FirePropertyChanged(Property.UndoCount);
			}
		}
	}

	public Wrap Wrap
	{
		get
		{
			return _wrap;
		}
		set
		{
			if (value != _wrap)
			{
				_wrap = value;
				FirePropertyChanged(Property.Wrap);
			}
		}
	}

	public int MaxLineLength
	{
		get
		{
			return _nMaxLineLength;
		}
		set
		{
			if (value < 0)
			{
				throw new ArgumentOutOfRangeException();
			}
			if (value != _nMaxLineLength)
			{
				_nMaxLineLength = value;
				FirePropertyChanged(Property.MaxLineLength);
			}
		}
	}

	public Folding Folding
	{
		get
		{
			return _folding;
		}
		set
		{
			if (value != _folding)
			{
				_folding = value;
				FirePropertyChanged(Property.Folding);
			}
		}
	}

	public string Font
	{
		get
		{
			return _stFont;
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (value != _stFont)
			{
				_stFont = value;
				InvalidateFontHandles();
				FirePropertyChanged(Property.Font);
			}
		}
	}

	public float FontSize
	{
		get
		{
			return _fFontSize;
		}
		set
		{
			if (value < 0f)
			{
				throw new ArgumentOutOfRangeException();
			}
			if (value != _fFontSize)
			{
				_fFontSize = value;
				InvalidateFontHandles();
				FirePropertyChanged(Property.FontSize);
			}
		}
	}

	public float ZoomedFontSize
	{
		get
		{
			if (_synEdControl != null)
			{
				return _fFontSize * _synEdControl.ZoomFactor;
			}
			return _fFontSize;
		}
	}

	public Color BackgroundColor
	{
		get
		{
			return _backgroundColor;
		}
		set
		{
			if (value != _backgroundColor)
			{
				_backgroundColor = value;
				_syntaxStyles[Token.NULL] = new SyntaxStyle(this, _foregroundColor, _backgroundColor, FontStyle.Regular);
				_syntaxStyles[Token.TAB] = new SyntaxStyle(this, _foregroundColor, _backgroundColor, FontStyle.Regular);
				_syntaxStyles[Token.WHITESPACE] = new SyntaxStyle(this, _foregroundColor, _backgroundColor, FontStyle.Regular);
				FirePropertyChanged(Property.BackgroundColor);
			}
		}
	}

	public bool LineHighlight
	{
		get
		{
			return _bLineHighlight;
		}
		set
		{
			if (value != _bLineHighlight)
			{
				_bLineHighlight = value;
				FirePropertyChanged(Property.LineHighlight);
			}
		}
	}

	public Color LineHighlightColor
	{
		get
		{
			return _lineHighlightColor;
		}
		set
		{
			if (value != _lineHighlightColor)
			{
				_lineHighlightColor = value;
				FirePropertyChanged(Property.LineHighlightColor);
			}
		}
	}

	public bool BlockHighlight
	{
		get
		{
			return _bBlockHighlight;
		}
		set
		{
			if (value != _bBlockHighlight)
			{
				_bBlockHighlight = value;
				FirePropertyChanged(Property.BlcokHighlight);
			}
		}
	}

	public Color BlockHighlightColor
	{
		get
		{
			return _blockHighlightColor;
		}
		set
		{
			if (value != _blockHighlightColor)
			{
				_blockHighlightColor = value;
				FirePropertyChanged(Property.BlockHighlightColor);
			}
		}
	}

	public bool EolMarkers
	{
		get
		{
			return _bEolMarkers;
		}
		set
		{
			if (value != _bEolMarkers)
			{
				_bEolMarkers = value;
				FirePropertyChanged(Property.EolMarkers);
			}
		}
	}

	public Color EolMarkerColor
	{
		get
		{
			return _eolMarkerColor;
		}
		set
		{
			if (value != _eolMarkerColor)
			{
				_eolMarkerColor = value;
				FirePropertyChanged(Property.EolMarkerColor);
			}
		}
	}

	public bool WrapGuide
	{
		get
		{
			return _bWrapGuide;
		}
		set
		{
			if (value != _bWrapGuide)
			{
				_bWrapGuide = value;
				FirePropertyChanged(Property.WrapGuide);
			}
		}
	}

	public Color WrapGuideColor
	{
		get
		{
			return _wrapGuideColor;
		}
		set
		{
			if (value != _wrapGuideColor)
			{
				_wrapGuideColor = value;
				FirePropertyChanged(Property.WrapGuideColor);
			}
		}
	}

	public Color CaretColor
	{
		get
		{
			return _caretColor;
		}
		set
		{
			if (value != _caretColor)
			{
				_caretColor = value;
				FirePropertyChanged(Property.CaretColor);
			}
		}
	}

	public Color SelectionColor
	{
		get
		{
			return _selectionColor;
		}
		set
		{
			if (value != _selectionColor)
			{
				_selectionColor = value;
				FirePropertyChanged(Property.SelectionColor);
			}
		}
	}

	public Color InactiveSelectionColor
	{
		get
		{
			return _inactiveSelectionColor;
		}
		set
		{
			if (value != _inactiveSelectionColor)
			{
				_inactiveSelectionColor = value;
				FirePropertyChanged(Property.InactiveSelectionColor);
			}
		}
	}

	public bool CaretBlink
	{
		get
		{
			return _bCaretBlink;
		}
		set
		{
			if (value != _bCaretBlink)
			{
				_bCaretBlink = value;
				FirePropertyChanged(Property.CaretBlink);
			}
		}
	}

	public bool BlockCaret
	{
		get
		{
			return _bBlockCaret;
		}
		set
		{
			if (value != _bBlockCaret)
			{
				_bBlockCaret = value;
				FirePropertyChanged(Property.BlockCaret);
			}
		}
	}

	public int ElectricBorders
	{
		get
		{
			return _nElectricBorders;
		}
		set
		{
			if (value < 0)
			{
				throw new ArgumentOutOfRangeException();
			}
			if (value != _nElectricBorders)
			{
				_nElectricBorders = value;
				FirePropertyChanged(Property.ElectricBorders);
			}
		}
	}

	public Color MarginBackgroundColor
	{
		get
		{
			return _marginBackgroundColor;
		}
		set
		{
			if (value != _marginBackgroundColor)
			{
				_marginBackgroundColor = value;
				FirePropertyChanged(Property.MarginBackgroundColor);
			}
		}
	}

	public Color MarginExtensionBackgroundColor
	{
		get
		{
			return _marginExtensionBackgroudColor;
		}
		set
		{
			if (value != _marginExtensionBackgroudColor)
			{
				_marginExtensionBackgroudColor = value;
				FirePropertyChanged(Property.MarginExtensionBackgroundColor);
			}
		}
	}

	public Color MarginForegroundColor
	{
		get
		{
			return _marginForegroundColor;
		}
		set
		{
			if (value != _marginForegroundColor)
			{
				_marginForegroundColor = value;
				FirePropertyChanged(Property.MarginForegroundColor);
			}
		}
	}

	public Color MarginHighlightColor
	{
		get
		{
			return _marginHighlightColor;
		}
		set
		{
			if (value != _marginHighlightColor)
			{
				_marginHighlightColor = value;
				FirePropertyChanged(Property.MarginHighlightColor);
			}
		}
	}

	public bool MarginBlockHighlight
	{
		get
		{
			return _bMarginBlockHighlight;
		}
		set
		{
			if (value != _bMarginBlockHighlight)
			{
				_bMarginBlockHighlight = value;
				FirePropertyChanged(Property.MarginBlockHighlight);
			}
		}
	}

	public Color MarginBlockHighlightColor
	{
		get
		{
			return _marginBlockHighlightColor;
		}
		set
		{
			if (value != _marginBlockHighlightColor)
			{
				_marginBlockHighlightColor = value;
				FirePropertyChanged(Property.MarginBlockHighlightColor);
			}
		}
	}

	public Color MarginFocusBorderColor
	{
		get
		{
			return _marginFocusBorderColor;
		}
		set
		{
			if (value != _marginFocusBorderColor)
			{
				_marginFocusBorderColor = value;
				FirePropertyChanged(Property.MarginFocusBorderColor);
			}
		}
	}

	public Color MarginNoFocusBorderColor
	{
		get
		{
			return _marginNoFocusBorderColor;
		}
		set
		{
			if (value != _marginNoFocusBorderColor)
			{
				_marginNoFocusBorderColor = value;
				FirePropertyChanged(Property.MarginNoFocusBorderColor);
			}
		}
	}

	public Color SingleLineCueTextColor
	{
		get
		{
			return _singleLineCueTextColor;
		}
		set
		{
			if (value != _singleLineCueTextColor)
			{
				_singleLineCueTextColor = value;
				FirePropertyChanged(Property.SingleLineCueTextColor);
			}
		}
	}

	public string MarginFont
	{
		get
		{
			return _stMarginFont;
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (value != _stMarginFont)
			{
				_stMarginFont = value;
				FirePropertyChanged(Property.MarginFont);
			}
		}
	}

	public float MarginFontSize
	{
		get
		{
			return _fMarginFontSize;
		}
		set
		{
			if (value < 0f)
			{
				throw new ArgumentOutOfRangeException();
			}
			if (value != _fMarginFontSize)
			{
				_fMarginFontSize = value;
				FirePropertyChanged(Property.MarginFontSize);
			}
		}
	}

	public float ZoomedMarginFontSize
	{
		get
		{
			if (_synEdControl != null)
			{
				return _fMarginFontSize * _synEdControl.ZoomFactor;
			}
			return _fMarginFontSize;
		}
	}

	public FontStyle MarginFontStyle
	{
		get
		{
			return _marginFontStyle;
		}
		set
		{
			if (value != _marginFontStyle)
			{
				_marginFontStyle = value;
				FirePropertyChanged(Property.MarginFontStyle);
			}
		}
	}

	public bool MarginLineNumbers
	{
		get
		{
			return _bMarginLineNumbers;
		}
		set
		{
			if (value != _bMarginLineNumbers)
			{
				_bMarginLineNumbers = value;
				FirePropertyChanged(Property.MarginLineNumbers);
			}
		}
	}

	public bool ShowMarginLine
	{
		get
		{
			return _showMarginLine;
		}
		set
		{
			if (value != _showMarginLine)
			{
				_showMarginLine = value;
				FirePropertyChanged(Property.ShowMarginLine);
			}
		}
	}

	public bool MarginHighlightCurrentLine
	{
		get
		{
			return _bMarginHighlightCurrentLine;
		}
		set
		{
			if (value != _bMarginHighlightCurrentLine)
			{
				_bMarginHighlightCurrentLine = value;
				FirePropertyChanged(Property.MarginHighlightCurrentLine);
			}
		}
	}

	public ClickAction MarginClickAction
	{
		get
		{
			return _marginClickAction;
		}
		set
		{
			if (value != _marginClickAction)
			{
				_marginClickAction = value;
				FirePropertyChanged(Property.MarginClickAction);
			}
		}
	}

	public ClickAction MarginShiftClickAction
	{
		get
		{
			return _marginShiftClickAction;
		}
		set
		{
			if (value != _marginShiftClickAction)
			{
				_marginShiftClickAction = value;
				FirePropertyChanged(Property.MarginShiftClickAction);
			}
		}
	}

	public ClickAction MarginControlClickAction
	{
		get
		{
			return _marginControlClickAction;
		}
		set
		{
			if (value != _marginControlClickAction)
			{
				_marginControlClickAction = value;
				FirePropertyChanged(Property.MarginControlClickAction);
			}
		}
	}

	public ClickAction MarginAltClickAction
	{
		get
		{
			return _marginAltClickAction;
		}
		set
		{
			if (value != _marginAltClickAction)
			{
				_marginAltClickAction = value;
				FirePropertyChanged(Property.MarginAltClickAction);
			}
		}
	}

	public SyntaxStyle FoldLineStyle
	{
		get
		{
			return _foldLineStyle;
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (value != _foldLineStyle)
			{
				_foldLineStyle = value;
				FirePropertyChanged(Property.FoldLineStyle);
			}
		}
	}

	public SyntaxStyle[] SyntaxStyles
	{
		get
		{
			return _syntaxStyles;
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (value.Length != 256)
			{
				throw new ArgumentException("Syntax style array must have a length of 256 elements.");
			}
			if (value != _syntaxStyles)
			{
				_syntaxStyles = value;
				FirePropertyChanged(Property.SyntaxStyles);
			}
		}
	}

	public bool ViewWhitespace
	{
		get
		{
			return _viewWhitespace;
		}
		set
		{
			if (value != _viewWhitespace)
			{
				_viewWhitespace = value;
				FirePropertyChanged(Property.ViewWhitespace);
			}
		}
	}

	public bool ViewIndentationGuides
	{
		get
		{
			return _viewIndentationGuides;
		}
		set
		{
			if (value != _viewIndentationGuides)
			{
				_viewIndentationGuides = value;
				FirePropertyChanged(Property.ViewIndentationGuides);
			}
		}
	}

	public Properties()
	{
		_foldLineStyle = new SyntaxStyle(this, Color.FromArgb(0, 153, 153), Color.FromArgb(238, 238, 238), FontStyle.Bold);
		_syntaxStyles = new SyntaxStyle[256];
		for (int i = 0; i < _syntaxStyles.Length; i++)
		{
			_syntaxStyles[i] = new SyntaxStyle(this, _foregroundColor, _backgroundColor, FontStyle.Regular);
		}
	}

	public void HandleZoomFactorChanged()
	{
		InvalidateFontHandles();
	}

	private void InvalidateFontHandles()
	{
		SyntaxStyle[] syntaxStyles = _syntaxStyles;
		for (int i = 0; i < syntaxStyles.Length; i++)
		{
			syntaxStyles[i].InvalidateFontHandle();
		}
		_foldLineStyle.InvalidateFontHandle();
	}

	private void FirePropertyChanged(Property property)
	{
		if (SynEdControl != null && SynEdControl.IsHandleCreated)
		{
			SynEdControl.PropertiesChanged();
		}
	}

	public void Dispose()
	{
		Dispose(bDisposing: true);
		GC.SuppressFinalize(this);
	}

	private void Dispose(bool bDisposing)
	{
		SyntaxStyle[] syntaxStyles = _syntaxStyles;
		for (int i = 0; i < syntaxStyles.Length; i++)
		{
			syntaxStyles[i].Dispose();
		}
		_foldLineStyle.Dispose();
	}

	~Properties()
	{
		Dispose(bDisposing: false);
	}
}
