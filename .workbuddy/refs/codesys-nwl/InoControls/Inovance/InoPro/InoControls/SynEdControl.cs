using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.Drawing.Text;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Windows.Automation.Provider;
using System.Windows.Forms;
using HtmlAgilityPack;
using Inovance.InoPro.InoControls.Controls.SynEd;
using Inovance.InoPro.InoLog;
using _3S.CoDeSys.ControlsContrib.CommandBar;
using _3S.CoDeSys.ControlsContrib.Controls;
using _3S.CoDeSys.PInvoke;
using _3S.CoDeSys.Utilities;
using _3S.CoDeSys.UtilitiesContrib;

namespace Inovance.InoPro.InoControls;

public class SynEdControl : UserControl
{
	public delegate void QueuedJob();

	private struct IconInfo
	{
		public bool fIcon;

		public int xHotspot;

		public int yHotspot;

		public IntPtr hbmMask;

		public IntPtr hbmColor;
	}

	private ChunkCache _chunkCache;

	private int _nMaxHorizontalScrollWidth;

	private int _nTabWidth;

	private int _nWrapMargin;

	private bool _bWrapToWidth;

	private int _nCharWidth;

	private bool _bScrollBarsInitialized;

	private bool _bQueuedScrollTo;

	private bool _bQueuedScrollToElectric;

	private bool _bQueuedFireCaretEvent;

	private bool _bMultiSelect;

	private LList<QueuedJob> _queuedJobs = new LList<QueuedJob>();

	private LList<Selection> _selection = new LList<Selection>();

	private bool _bBlink = true;

	private int _nFirstLine;

	private int _nFirstPhysicalLine;

	private int _nLastPhysicalLine;

	private int _nLastScreenLine;

	private bool _bLastLinePartial;

	private int _nVisibleLineCount;

	private int _nHorizontalOffset;

	private bool _bBufferChanging;

	private Buffer _buffer;

	private FoldVisibilityManager _fvm;

	private int _nCaret;

	private int _nCaretLine;

	private int _nCaretScreenLine;

	private int _blockStartPosition = -1;

	private int _blockStartLength = -1;

	private int _blockStartLine = -1;

	private int _blockEndPosition = -1;

	private int _blockEndLength = -1;

	private int _blockEndLine = -1;

	private int _nMagicCaret;

	private bool _bOverwrite;

	private int _nSubsequentHome;

	private int _nSubsequentEnd;

	private bool _bDelayedUpdate;

	private bool _bDelayedMultilineUpdate;

	private int _nDelayedRepaintStart;

	private int _nDelayedRepaintEnd;

	private bool _bDelayedRecalculateLastPhysicalLine;

	private int _nDragStartLine;

	private int _nDragStartOffset;

	private int _nDragStart;

	private bool _bDragged;

	private int _nDndCaret = -1;

	private int _nDndCaretLine = -1;

	private int _nDndSourceOffset = -1;

	private int _nDndSourceLength = -1;

	private int _nClickCount;

	private Properties _properties = new Properties();

	private bool _bContainsFocus;

	private MarkRange _holdPosition;

	private int _nRecentlyChangedLine = -1;

	private bool _bDelayedNotifyLineChangedCommitted;

	private bool _bInPropertiesChanged;

	private IntelliSenseView _intellisense;

	private int _intellisensePosition = -1;

	private bool _bSuppressNextKeyEvent;

	private bool _bSingleLine;

	private bool _bIsHandleExisting;

	private bool _bControlReturnForNewline;

	private bool _paintReadOnlyState = true;

	private int _marginDragStartLine = -1;

	private ToolTip _quickTip = new ToolTip();

	private QuickTipData _quickTipData;

	private int _quickTipPosition = -1;

	private Point _quickTipPoint = Point.Empty;

	private Size _quickTipSize = Size.Empty;

	private bool _bDisposing;

	private bool _bDuringUpdateScrollbars;

	private bool _duringTextAreaDrapDrop;

	private float _fZoomFactor = 1f;

	private Icon _zoomIcon;

	private int _zoomValueWidth = -1;

	private CommandBarContextMenu _zoomContextMenu = new CommandBarContextMenu();

	private readonly Dictionary<string, float> DefaultZoomValues = new Dictionary<string, float>();

	private bool _bShowZoomButtons = true;

	private bool _bDuringUserInput;

	private SynEdControlUiaProvider _uiaProvider;

	private bool _bAcceptsTab = true;

	private bool _bAcceptsEnter = true;

	private bool _bAcceptsEscape = true;

	private string _singleLineCueText = string.Empty;

	private bool _singleLinePaintCueEvenIfFocused = true;

	private static Cursor ALT_CURSOR;

	private WeakMulticastDelegate _ehVisiblePartChanged;

	private WeakMulticastDelegate _ehContentModifying;

	private WeakMulticastDelegate _ehContentInserted;

	private WeakMulticastDelegate _ehContentRemoved;

	private WeakMulticastDelegate _ehLineChangeCommitted;

	private WeakMulticastDelegate _ehDirtyChanged;

	private WeakMulticastDelegate _ehCaretUpdate;

	private WeakMulticastDelegate _ehFoldLevelChanged;

	private WeakMulticastDelegate _ehMarkInserted;

	private WeakMulticastDelegate _ehMarkRemoved;

	private WeakMulticastDelegate _ehScrollVertically;

	private WeakMulticastDelegate _ehScrollHorizontally;

	private WeakMulticastDelegate _ehMarginContextMenu;

	private WeakMulticastDelegate _ehTextAreaContextMenu;

	private WeakMulticastDelegate _ehTextAreaBeginDragDrop;

	private WeakMulticastDelegate _ehTextAreaQueryTextToDrop;

	private WeakMulticastDelegate _queryTextAreaDragDropEffects;

	private WeakMulticastDelegate _ehZoomFactorChanged;

	private WeakMulticastDelegate _ehIntellisenseRecentComponentRegistry;

	private WeakMulticastDelegate _chunkCacheUpdate;

	private IContainer components;

	private Button _zoomButton;

	private UnselectableButton _zoomValue;

	private MyHScrollBar _horzScrollBar;

	private MyVScrollBar _vertScrollBar;

	private System.Windows.Forms.Timer _caretTimer;

	private Margin _margin;

	private TextArea _textArea;

	[Browsable(false)]
	public IntelliSenseView IntelliSense => _intellisense;

	[Browsable(false)]
	public int IntelliSensePosition => _intellisensePosition;

	[Browsable(false)]
	public TextArea TextArea => _textArea;

	[Browsable(false)]
	public Margin MarginArea => _margin;

	internal ChunkCache ChunkCache => _chunkCache;

	internal FoldVisibilityManager FoldVisibilityManager => _fvm;

	[Browsable(false)]
	public Buffer Buffer
	{
		get
		{
			return _buffer;
		}
		set
		{
			if (value == _buffer)
			{
				return;
			}
			try
			{
				_bBufferChanging = true;
				if (_buffer != null)
				{
					SelectNone();
					_nCaretLine = 0;
					_nCaret = 0;
					_nCaretScreenLine = 0;
					_blockStartLine = -1;
					_blockStartPosition = -1;
					_blockStartLength = -1;
					_blockEndLine = -1;
					_blockEndPosition = -1;
					_blockEndLength = -1;
					_buffer.FoldVisibilityManager = null;
					_buffer.SynEdControl = null;
				}
				_buffer = value;
				_fvm = new FoldVisibilityManager(_buffer, _buffer.OffsetManager, this);
				_buffer.FoldVisibilityManager = _fvm;
				_buffer.SynEdControl = this;
				_nFirstLine = 0;
				_nMaxHorizontalScrollWidth = 0;
				_nFirstPhysicalLine = _fvm.FirstVisibleLine;
				_chunkCache.SetFirstLine(0, _nFirstPhysicalLine, bBufferSwitch: true);
				PropertiesChanged();
				RecalculateLastPhysicalLine();
				_textArea.Repaint();
				_margin.Repaint();
				UpdateScrollBars();
				UpdateQuickTip(query: false);
				FireScrollEvent(bVertical: true);
			}
			finally
			{
				_bBufferChanging = false;
			}
		}
	}

	[Browsable(false)]
	public Properties Properties => _properties;

	[Browsable(false)]
	public int FirstLine
	{
		get
		{
			return _nFirstLine;
		}
		set
		{
			if (value != _nFirstLine)
			{
				SetFirstLine(value);
			}
		}
	}

	[Browsable(false)]
	public int VisibleLineCount => _nVisibleLineCount;

	[Browsable(false)]
	public int FirstPhysicalLine => _nFirstPhysicalLine;

	[Browsable(false)]
	public int LastPhysicalLine => _nLastPhysicalLine;

	[Browsable(false)]
	public int HorizontalOffset
	{
		get
		{
			return _nHorizontalOffset;
		}
		set
		{
			if (value != _nHorizontalOffset)
			{
				_nHorizontalOffset = value;
				if (_nHorizontalOffset != _horzScrollBar.Value)
				{
					UpdateScrollBars();
				}
				_textArea.Repaint();
				UpdateQuickTip(query: false);
				FireScrollEvent(bVertical: false);
			}
		}
	}

	internal int MaxHorizontalScrollWidth => _nMaxHorizontalScrollWidth;

	internal int CharWidth => _nCharWidth;

	internal int TabWidth => _nTabWidth;

	internal bool WrapToWidth => _bWrapToWidth;

	internal int WrapMargin => _nWrapMargin;

	[Browsable(false)]
	public bool CanUndo => _buffer.CanUndo;

	[Browsable(false)]
	public bool CanRedo => _buffer.CanRedo;

	[Browsable(false)]
	public bool CanCut
	{
		get
		{
			if (_buffer.Length > 0)
			{
				return !_buffer.ReadOnly;
			}
			return false;
		}
	}

	[Browsable(false)]
	public bool CanCopy => _buffer.Length > 0;

	[Browsable(false)]
	public bool CanPaste
	{
		get
		{
			if (!_buffer.ReadOnly)
			{
				try
				{
					return Clipboard.GetDataObject()?.GetDataPresent(DataFormats.StringFormat) ?? false;
				}
				catch
				{
				}
			}
			return false;
		}
	}

	[Browsable(false)]
	public bool CanDelete
	{
		get
		{
			if (_buffer.Length > 0)
			{
				return !_buffer.ReadOnly;
			}
			return false;
		}
	}

	[Browsable(false)]
	public bool CanSelectAll => _buffer.Length > 0;

	[Browsable(false)]
	public override string Text
	{
		get
		{
			return _buffer.GetText(0, _buffer.Length);
		}
		set
		{
			int caretPosition = CaretPosition;
			int num = ((_selection.Count > 0) ? _selection[0].Start : (-1));
			int num2 = ((_selection.Count > 0) ? _selection[0].End : (-1));
			try
			{
				_buffer.BeginCompoundAction();
				_buffer.Remove(0, _buffer.Length);
				_buffer.Insert(0, value);
			}
			finally
			{
				_buffer.EndCompoundAction();
				if (num >= 0 && num2 >= num && num2 < value.Length)
				{
					num2 = Math.Min(num2, value.Length);
					SetSelection(new RangeSelection(num, num2));
				}
				caretPosition = Math.Min(caretPosition, value.Length);
				MoveCaretPosition(caretPosition);
			}
		}
	}

	public bool SuppressPropertyChanged { get; set; }

	public bool ControlReturnForNewline
	{
		get
		{
			return _bControlReturnForNewline;
		}
		set
		{
			_bControlReturnForNewline = value;
		}
	}

	[Browsable(false)]
	public int SelectionCount => _selection.Count;

	[Browsable(false)]
	public Selection[] Selection
	{
		get
		{
			return _selection.ToArray();
		}
		set
		{
			InvalidateSelectedLines();
			_selection.Clear();
			if (value != null)
			{
				foreach (Selection addMe in value)
				{
					_AddToSelection(addMe);
				}
			}
			FireCaretEvent();
		}
	}

	[Browsable(false)]
	public string SelectedText
	{
		get
		{
			return GetSelectedText("\n");
		}
		set
		{
			if (!_buffer.Modifiable)
			{
				throw new InvalidOperationException(Strings.TextCannotBeModified);
			}
			Selection[] selection = Selection;
			if (selection != null && selection.Length == 0)
			{
				_buffer.Insert(_nCaret, value);
			}
			else
			{
				try
				{
					int num = -1;
					int nCaret = _nCaret;
					_buffer.BeginCompoundAction();
					for (int i = 0; i < selection.Length; i++)
					{
						num = selection[i].SetText(_buffer, value);
					}
					if (_intellisensePosition == nCaret)
					{
						_intellisensePosition = num - (value?.Length ?? 0);
					}
					MoveCaretPosition(num);
				}
				finally
				{
					_buffer.EndCompoundAction();
				}
			}
			SelectNone();
		}
	}

	[Browsable(false)]
	public int[] SelectedLines
	{
		get
		{
			if (_selection.Count == 0)
			{
				return new int[1] { _nCaretLine };
			}
			LHashSet<int> lHashSet = new LHashSet<int>();
			foreach (Selection item in _selection)
			{
				int num = ((item.End == _buffer.GetLineStartOffset(item.EndLine)) ? (item.EndLine - 1) : item.EndLine);
				for (int i = item.StartLine; i <= num; i++)
				{
					lHashSet.Add(i);
				}
			}
			int[] array = new int[lHashSet.Count];
			lHashSet.CopyTo(array);
			Array.Sort(array);
			return array;
		}
	}

	[Browsable(false)]
	public int CaretPosition
	{
		get
		{
			return _nCaret;
		}
		set
		{
			SetCaretPosition(value, bDoElectricScroll: true);
		}
	}

	[Browsable(false)]
	public int CaretLine => _nCaretLine;

	[Browsable(false)]
	public int DndCaretPosition => _nDndCaret;

	[Browsable(false)]
	public int BlockStartPosition => _blockStartPosition;

	[Browsable(false)]
	public int BlockStartLength => _blockStartLength;

	[Browsable(false)]
	public int BlockStartLine => _blockStartLine;

	[Browsable(false)]
	public int BlockEndPosition => _blockEndPosition;

	[Browsable(false)]
	public int BlockEndLength => _blockEndLength;

	[Browsable(false)]
	public int BlockEndLine => _blockEndLine;

	public bool Overwrite
	{
		get
		{
			return _bOverwrite;
		}
		set
		{
			_bBlink = true;
			_bOverwrite = value;
			if (_bIsHandleExisting)
			{
				_caretTimer.Stop();
				_caretTimer.Start();
			}
			InvalidateLine(_nCaretLine);
		}
	}

	public bool MultiSelect
	{
		get
		{
			return _bMultiSelect;
		}
		set
		{
			_bMultiSelect = value;
		}
	}

	internal bool CaretVisible
	{
		get
		{
			if (_bBlink)
			{
				return base.ContainsFocus;
			}
			return false;
		}
	}

	internal bool BlockHighlightVisible
	{
		get
		{
			if (_blockStartLine != -1 && _blockEndLine != -1 && HasFocus)
			{
				if (!_fvm.IsLineVisible(_blockStartLine))
				{
					return _fvm.IsLineVisible(_blockEndLine);
				}
				return true;
			}
			return false;
		}
	}

	public bool HasFocus
	{
		get
		{
			if (!Focused && !_margin.Focused && !_textArea.Focused && !_vertScrollBar.Focused)
			{
				return _horzScrollBar.Focused;
			}
			return true;
		}
	}

	private int MarkPosition
	{
		get
		{
			Selection selectionAtOffset = GetSelectionAtOffset(_nCaret);
			if (selectionAtOffset == null)
			{
				return _nCaret;
			}
			if (selectionAtOffset.Start == _nCaret)
			{
				return selectionAtOffset.End;
			}
			if (selectionAtOffset.End == _nCaret)
			{
				return selectionAtOffset.Start;
			}
			return _nCaret;
		}
	}

	private int MarkLine
	{
		get
		{
			if (_selection.Count != 1)
			{
				return _nCaretLine;
			}
			Selection selection = _selection[0];
			if (selection.Start == _nCaret)
			{
				return selection.EndLine;
			}
			if (selection.End == _nCaret)
			{
				return selection.StartLine;
			}
			return _nCaretLine;
		}
	}

	internal bool DuringUpdateScrollBars => _bDuringUpdateScrollbars;

	public bool DuringTextAreaDragDrop => _duringTextAreaDrapDrop;

	public bool SingleLine
	{
		get
		{
			return _bSingleLine;
		}
		set
		{
			_bSingleLine = value;
			_buffer.SingleLine = value;
			_margin.Visible = !_bSingleLine;
			_horzScrollBar.Visible = !_bSingleLine;
			_vertScrollBar.Visible = !_bSingleLine;
			if (_bSingleLine)
			{
				_properties.LineHighlight = false;
			}
			PerformLayout();
		}
	}

	private IRawElementProviderSimple Provider
	{
		get
		{
			if (_uiaProvider == null)
			{
				_uiaProvider = new SynEdControlUiaProvider(this);
			}
			return _uiaProvider;
		}
	}

	[Browsable(true)]
	public bool AcceptsTab
	{
		get
		{
			return _bAcceptsTab;
		}
		set
		{
			_bAcceptsTab = value;
		}
	}

	[Browsable(true)]
	public bool AcceptsEnter
	{
		get
		{
			return _bAcceptsEnter;
		}
		set
		{
			_bAcceptsEnter = value;
		}
	}

	[Browsable(true)]
	public bool AcceptsEscape
	{
		get
		{
			return _bAcceptsEscape;
		}
		set
		{
			_bAcceptsEscape = value;
		}
	}

	public bool PaintReadOnlyState
	{
		get
		{
			return _paintReadOnlyState;
		}
		set
		{
			if (_paintReadOnlyState != value)
			{
				_paintReadOnlyState = value;
				Invalidate();
			}
		}
	}

	[Browsable(true)]
	public string SingleLineCueText
	{
		get
		{
			return _singleLineCueText;
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException("SingleLineCueText");
			}
			_singleLineCueText = value;
			Invalidate();
		}
	}

	[Browsable(true)]
	public bool SingleLineCueEvenIfFocused
	{
		get
		{
			return _singleLinePaintCueEvenIfFocused;
		}
		set
		{
			_singleLinePaintCueEvenIfFocused = value;
			Invalidate();
		}
	}

	private Rectangle ZoomButtonBounds
	{
		get
		{
			Rectangle result = new Rectangle(base.Width - 20, base.Height - 20, 20, 20);
			if (_horzScrollBar.Visible)
			{
				result.Offset(0, -SystemInformation.HorizontalScrollBarHeight);
			}
			if (_vertScrollBar.Visible)
			{
				result.Offset(-SystemInformation.VerticalScrollBarWidth, 0);
			}
			return result;
		}
	}

	private Rectangle ZoomValueBounds
	{
		get
		{
			if (_zoomValueWidth < 0)
			{
				using (CreateGraphics())
				{
					_zoomValueWidth = System.Windows.Forms.TextRenderer.MeasureText("10000 %", Font).Width;
				}
			}
			return new Rectangle(ZoomButtonBounds.Left - _zoomValueWidth, ZoomButtonBounds.Top, _zoomValueWidth, ZoomButtonBounds.Height);
		}
	}

	public float ZoomFactor
	{
		get
		{
			return _fZoomFactor;
		}
		set
		{
			if (_fZoomFactor <= 0f)
			{
				throw new ArgumentOutOfRangeException("Zoom factor must be positive.");
			}
			if (value != _fZoomFactor)
			{
				_fZoomFactor = value;
				Properties.HandleZoomFactorChanged();
				OnZoomFactorChanged(EventArgs.Empty);
				_margin.ZoomFactorChanged();
				DoLayout();
				Refresh();
			}
			float? num = null;
			_zoomValue.Text = $"{(int)Math.Round(_fZoomFactor * 100f):d} %";
			num = (float)Math.Round(_fZoomFactor, 2);
			_zoomContextMenu.Items.Clear();
			bool flag = false;
			foreach (KeyValuePair<string, float> defaultZoomValue in DefaultZoomValues)
			{
				if (num.HasValue && num > defaultZoomValue.Value && !flag)
				{
					int num2 = (int)Math.Round(ZoomFactor * 100f);
					CommandBarCheckBox commandBarCheckBox = _zoomContextMenu.Items.AddCheckBox($"{num2:d}%");
					commandBarCheckBox.IsChecked = true;
					commandBarCheckBox.Click += OnCustomZoomClick;
					flag = true;
				}
				CommandBarCheckBox commandBarCheckBox2 = _zoomContextMenu.Items.AddCheckBox(defaultZoomValue.Key);
				commandBarCheckBox2.Click += OnDefaultZoomClick;
				if (!num.HasValue)
				{
					int num3 = (int)Math.Round(ZoomFactor * 100f);
					string text = $"{num3:d}%";
					if (commandBarCheckBox2.Text == text)
					{
						commandBarCheckBox2.IsChecked = true;
					}
				}
				if (num.HasValue && num == defaultZoomValue.Value && !flag)
				{
					flag = true;
					commandBarCheckBox2.IsChecked = true;
				}
			}
			if (num.HasValue && !flag)
			{
				int num4 = (int)Math.Round(ZoomFactor * 100f);
				_zoomContextMenu.Items.AddCheckBox($"{num4:d}%").IsChecked = true;
			}
			_zoomContextMenu.Items.AddSeparator();
			_zoomContextMenu.Items.AddButton("...", OnZoomArbitrary);
		}
	}

	public bool ShowZoomButtons
	{
		get
		{
			return _bShowZoomButtons;
		}
		set
		{
			_bShowZoomButtons = value;
			Button zoomButton = _zoomButton;
			bool flag = (_zoomValue.Visible = _bShowZoomButtons);
			bool visible = flag;
			zoomButton.Visible = visible;
		}
	}

	public event EventHandler VisiblePartChanged
	{
		add
		{
			_ehVisiblePartChanged = WeakMulticastDelegate.CombineUnique(_ehVisiblePartChanged, value);
		}
		remove
		{
			_ehVisiblePartChanged = WeakMulticastDelegate.Remove(_ehVisiblePartChanged, value);
		}
	}

	public event ContentModifyingEventHandler ContentModifying
	{
		add
		{
			_ehContentModifying = WeakMulticastDelegate.CombineUnique(_ehContentModifying, value);
		}
		remove
		{
			_ehContentModifying = WeakMulticastDelegate.Remove(_ehContentModifying, value);
		}
	}

	public event ContentInsertedEventHandler ContentInserted
	{
		add
		{
			_ehContentInserted = WeakMulticastDelegate.CombineUnique(_ehContentInserted, value);
		}
		remove
		{
			_ehContentInserted = WeakMulticastDelegate.Remove(_ehContentInserted, value);
		}
	}

	public event ContentRemovedEventHandler ContentRemoved
	{
		add
		{
			_ehContentRemoved = WeakMulticastDelegate.CombineUnique(_ehContentRemoved, value);
		}
		remove
		{
			_ehContentRemoved = WeakMulticastDelegate.Remove(_ehContentRemoved, value);
		}
	}

	public event LineChangeCommittedEventHandler LineChangeCommitted
	{
		add
		{
			_ehLineChangeCommitted = WeakMulticastDelegate.CombineUnique(_ehLineChangeCommitted, value);
		}
		remove
		{
			_ehLineChangeCommitted = WeakMulticastDelegate.Remove(_ehLineChangeCommitted, value);
		}
	}

	public event DirtyChangedEventHandler DirtyChanged
	{
		add
		{
			_ehDirtyChanged = WeakMulticastDelegate.CombineUnique(_ehDirtyChanged, value);
		}
		remove
		{
			_ehDirtyChanged = WeakMulticastDelegate.Remove(_ehDirtyChanged, value);
		}
	}

	public event CaretUpdateEventHandler CaretUpdate
	{
		add
		{
			_ehCaretUpdate = WeakMulticastDelegate.CombineUnique(_ehCaretUpdate, value);
		}
		remove
		{
			_ehCaretUpdate = WeakMulticastDelegate.Remove(_ehCaretUpdate, value);
		}
	}

	public event FoldLevelChangedEventHandler FoldLevelChanged
	{
		add
		{
			_ehFoldLevelChanged = WeakMulticastDelegate.CombineUnique(_ehFoldLevelChanged, value);
		}
		remove
		{
			_ehFoldLevelChanged = WeakMulticastDelegate.Remove(_ehFoldLevelChanged, value);
		}
	}

	public event MarkInsertedEventHandler MarkInserted
	{
		add
		{
			_ehMarkInserted = WeakMulticastDelegate.CombineUnique(_ehMarkInserted, value);
		}
		remove
		{
			_ehMarkInserted = WeakMulticastDelegate.Remove(_ehMarkInserted, value);
		}
	}

	public event MarkRemovedEventHandler MarkRemoved
	{
		add
		{
			_ehMarkRemoved = WeakMulticastDelegate.CombineUnique(_ehMarkRemoved, value);
		}
		remove
		{
			_ehMarkRemoved = WeakMulticastDelegate.Remove(_ehMarkRemoved, value);
		}
	}

	public event ScrollVerticallyEventHandler ScrollVertically
	{
		add
		{
			_ehScrollVertically = WeakMulticastDelegate.CombineUnique(_ehScrollVertically, value);
		}
		remove
		{
			_ehScrollVertically = WeakMulticastDelegate.Remove(_ehScrollVertically, value);
		}
	}

	public event ScrollHorizontallyEventHandler ScrollHorizontally
	{
		add
		{
			_ehScrollHorizontally = WeakMulticastDelegate.CombineUnique(_ehScrollHorizontally, value);
		}
		remove
		{
			_ehScrollHorizontally = WeakMulticastDelegate.Remove(_ehScrollHorizontally, value);
		}
	}

	public event EventHandler MarginContextMenu
	{
		add
		{
			_ehMarginContextMenu = WeakMulticastDelegate.CombineUnique(_ehMarginContextMenu, value);
		}
		remove
		{
			_ehMarginContextMenu = WeakMulticastDelegate.Remove(_ehMarginContextMenu, value);
		}
	}

	public event EventHandler TextAreaContextMenu
	{
		add
		{
			_ehTextAreaContextMenu = WeakMulticastDelegate.CombineUnique(_ehTextAreaContextMenu, value);
		}
		remove
		{
			_ehTextAreaContextMenu = WeakMulticastDelegate.Remove(_ehTextAreaContextMenu, value);
		}
	}

	public event EventHandler<BeginDragDropEventArgs> TextAreaBeginDragDrop
	{
		add
		{
			_ehTextAreaBeginDragDrop = WeakMulticastDelegate.CombineUnique(_ehTextAreaBeginDragDrop, value);
		}
		remove
		{
			_ehTextAreaBeginDragDrop = WeakMulticastDelegate.Remove(_ehTextAreaBeginDragDrop, value);
		}
	}

	public event EventHandler<QueryTextToDropEventArgs> TextAreaQueryTextToDrop
	{
		add
		{
			_ehTextAreaQueryTextToDrop = WeakMulticastDelegate.CombineUnique(_ehTextAreaQueryTextToDrop, value);
		}
		remove
		{
			_ehTextAreaQueryTextToDrop = WeakMulticastDelegate.Remove(_ehTextAreaQueryTextToDrop, value);
		}
	}

	public event EventHandler<QueryTextAreaDragDropEffectsEventArgs> QueryTextAreaDragDropEffects
	{
		add
		{
			_queryTextAreaDragDropEffects = WeakMulticastDelegate.CombineUnique(_queryTextAreaDragDropEffects, value);
		}
		remove
		{
			_queryTextAreaDragDropEffects = WeakMulticastDelegate.Remove(_queryTextAreaDragDropEffects, value);
		}
	}

	public event EventHandler ZoomFactorChanged
	{
		add
		{
			_ehZoomFactorChanged = WeakMulticastDelegate.CombineUnique(_ehZoomFactorChanged, value);
		}
		remove
		{
			_ehZoomFactorChanged = WeakMulticastDelegate.Remove(_ehZoomFactorChanged, value);
		}
	}

	public event EventHandler<RegisterRecentIntellisenseComponentEventArgs> RegisterRecentIntellisenseComponent
	{
		add
		{
			_ehIntellisenseRecentComponentRegistry = WeakMulticastDelegate.CombineUnique(_ehIntellisenseRecentComponentRegistry, value);
		}
		remove
		{
			_ehIntellisenseRecentComponentRegistry = WeakMulticastDelegate.Remove(_ehIntellisenseRecentComponentRegistry, value);
		}
	}

	public event EventHandler<ChunkCacheUpdateEventArgs> ChunkCacheUpdate
	{
		add
		{
			_chunkCacheUpdate = WeakMulticastDelegate.CombineUnique(_chunkCacheUpdate, value);
		}
		remove
		{
			_chunkCacheUpdate = WeakMulticastDelegate.Remove(_chunkCacheUpdate, value);
		}
	}

	private void SetFirstLine(int value)
	{
		_nFirstLine = Math.Max(0, Math.Min(_fvm.VirtualLineCount - 1, value));
		_nFirstPhysicalLine = _fvm.VirtualToPhysical(_nFirstLine);
		_nMaxHorizontalScrollWidth = 0;
		_chunkCache.SetFirstLine(_nFirstLine, _nFirstPhysicalLine, bBufferSwitch: false);
		RecalculateLastPhysicalLine();
		_textArea.Repaint();
		_margin.Repaint();
		if (_nFirstLine != _vertScrollBar.Value)
		{
			UpdateScrollBars();
		}
		UpdateQuickTip(query: false);
		FireScrollEvent(bVertical: true);
	}

	public void ResumePropetyChanged()
	{
		SuppressPropertyChanged = false;
		PropertiesChanged();
	}

	static SynEdControl()
	{
		Icon icon = ResourceHelper.LoadIcon(typeof(SynEdControl), "Inovance.InoPro.InoControls.Images.ArrowRight.ico");
		IconInfo pIconInfo = default(IconInfo);
		GetIconInfo(icon.Handle, ref pIconInfo);
		pIconInfo.xHotspot = 19;
		pIconInfo.yHotspot = 5;
		pIconInfo.fIcon = false;
		IntPtr intPtr = CreateIconIndirect(ref pIconInfo);
		ALT_CURSOR = ((intPtr != IntPtr.Zero) ? new Cursor(intPtr) : System.Windows.Forms.Cursors.Default);
	}

	public SynEdControl()
	{
		SuppressPropertyChanged = true;
		InitializeComponent();
		SuppressPropertyChanged = false;
		SetStyle(ControlStyles.AllPaintingInWmPaint, value: true);
		SetStyle(ControlStyles.DoubleBuffer, value: true);
		SetStyle(ControlStyles.UserPaint, value: true);
		AttachToEvents();
		_buffer = new Buffer(_properties);
		_fvm = new FoldVisibilityManager(_buffer, _buffer.OffsetManager, this);
		_buffer.FoldVisibilityManager = _fvm;
		_buffer.SynEdControl = this;
		_textArea.Owner = this;
		_margin.Owner = this;
		_nFirstPhysicalLine = _fvm.FirstVisibleLine;
		_chunkCache = new ChunkCache(this);
		RecalculateVisibleLines();
		_chunkCache.SetFirstLine(0, _nFirstPhysicalLine, bBufferSwitch: true);
		RecalculateLastPhysicalLine();
		PropertiesChanged();
		UpdateScrollBars();
		UpdateQuickTip(query: false);
		FireScrollEvent(bVertical: true);
		_properties.SynEdControl = this;
		_quickTip.OwnerDraw = true;
		_zoomIcon = ResourceHelper.LoadIcon(typeof(WizardControl), "_3S.CoDeSys.ControlsContrib.Resources.Zoom.ico");
		_zoomButton.Image = _zoomIcon.ToBitmap();
		DefaultZoomValues.Add("400%", 4f);
		DefaultZoomValues.Add("200%", 2f);
		DefaultZoomValues.Add("150%", 1.5f);
		DefaultZoomValues.Add("100%", 1f);
		DefaultZoomValues.Add("50%", 0.5f);
		DefaultZoomValues.Add("25%", 0.25f);
		ZoomFactor = _fZoomFactor;
	}

	private void DetachFromEvents()
	{
		if (_quickTip != null)
		{
			_quickTip.Popup -= OnQuickTipPopup;
			_quickTip.Draw -= OnQuickTipDraw;
		}
		if (_textArea != null)
		{
			_textArea.MouseWheel -= OnTextAreaMouseWheel;
			_textArea.DragDrop -= OnTextAreaDragDrop;
			_textArea.DragEnter -= OnTextAreaDragEnter;
			_textArea.DragOver -= OnTextAreaDragOver;
			_textArea.DragLeave -= OnTextAreaDragLeave;
			_textArea.GiveFeedback -= OnTextAreaGiveFeedback;
			_textArea.KeyUp -= OnTextAreaKeyUp;
			_textArea.MouseDown -= OnTextAreaMouseDown;
			_textArea.MouseMove -= OnTextAreaMouseMove;
			_textArea.MouseUp -= OnTextAreaMouseUp;
		}
		if (_margin != null)
		{
			_margin.MouseWheel -= OnMarginMouseWheel;
			_margin.MouseDown -= OnMarginMouseDown;
			_margin.MouseMove -= OnMarginMouseMove;
			_margin.MouseUp -= OnMarginMouseUp;
		}
		if (_zoomButton != null)
		{
			_zoomButton.Click -= OnZoomButtonClick;
		}
		if (_caretTimer != null)
		{
			_caretTimer.Tick -= OnCaretTimerTick;
		}
		if (_vertScrollBar != null)
		{
			_vertScrollBar.ValueChanged -= OnVertScrollBarValueChanged;
		}
		if (_horzScrollBar != null)
		{
			_horzScrollBar.ValueChanged -= OnHorzScrollBarValueChanged;
		}
	}

	private void AttachToEvents()
	{
		if (_quickTip != null)
		{
			_quickTip.Popup += OnQuickTipPopup;
			_quickTip.Draw += OnQuickTipDraw;
		}
		if (_textArea != null)
		{
			_textArea.MouseWheel += OnTextAreaMouseWheel;
			_textArea.DragDrop += OnTextAreaDragDrop;
			_textArea.DragEnter += OnTextAreaDragEnter;
			_textArea.DragOver += OnTextAreaDragOver;
			_textArea.DragLeave += OnTextAreaDragLeave;
			_textArea.GiveFeedback += OnTextAreaGiveFeedback;
			_textArea.KeyUp += OnTextAreaKeyUp;
			_textArea.MouseDown += OnTextAreaMouseDown;
			_textArea.MouseMove += OnTextAreaMouseMove;
			_textArea.MouseUp += OnTextAreaMouseUp;
		}
		if (_margin != null)
		{
			_margin.MouseWheel += OnMarginMouseWheel;
			_margin.MouseDown += OnMarginMouseDown;
			_margin.MouseMove += OnMarginMouseMove;
			_margin.MouseUp += OnMarginMouseUp;
		}
		if (_zoomButton != null)
		{
			_zoomButton.Click += OnZoomButtonClick;
		}
		if (_caretTimer != null)
		{
			if (SystemInformation.CaretBlinkTime > 0)
			{
				_caretTimer.Interval = SystemInformation.CaretBlinkTime;
				_caretTimer.Tick += OnCaretTimerTick;
			}
			else
			{
				_bBlink = true;
			}
		}
		if (_vertScrollBar != null)
		{
			_vertScrollBar.ValueChanged += OnVertScrollBarValueChanged;
		}
		if (_horzScrollBar != null)
		{
			_horzScrollBar.ValueChanged += OnHorzScrollBarValueChanged;
		}
	}

	protected override void OnLayout(LayoutEventArgs levent)
	{
		base.OnLayout(levent);
		DoLayout();
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
		Application.Idle += OnIdle;
		Button zoomButton = _zoomButton;
		Color color = (_zoomValue.BackColor = SystemColors.Control);
		Color color3 = (zoomButton.BackColor = color);
		Button zoomButton2 = _zoomButton;
		bool flag = (_zoomValue.Visible = _bShowZoomButtons);
		bool visible = flag;
		zoomButton2.Visible = visible;
	}

	internal void SetScrollBarsInitialized()
	{
		_bScrollBarsInitialized = true;
	}

	public void Undo()
	{
		int num = _buffer.Undo();
		if (num >= 0)
		{
			CaretPosition = num;
		}
	}

	public void Redo()
	{
		int num = _buffer.Redo();
		if (num >= 0)
		{
			CaretPosition = num;
		}
	}

	public void Cut()
	{
		string selectedText = SelectedText;
		if (selectedText != null && selectedText.Length > 0)
		{
			PutTextIntoClipboard(selectedText);
			Delete();
		}
		else if (_buffer.Length > 0)
		{
			string stText = _buffer.GetLineText(CaretLine) + "\n";
			PutTextIntoClipboard(stText);
			DeleteLine();
		}
	}

	public void Copy()
	{
		string selectedText = SelectedText;
		if (selectedText != null && selectedText.Length > 0)
		{
			PutTextIntoClipboard(selectedText);
		}
		else if (_buffer.Length > 0)
		{
			string stText = _buffer.GetLineText(CaretLine) + "\n";
			PutTextIntoClipboard(stText);
		}
	}

	private void PutTextIntoClipboard(string stText)
	{
		stText = stText.Replace("\n", Environment.NewLine);
		for (int i = 0; i < 5; i++)
		{
			try
			{
				Clipboard.SetDataObject(stText, copy: true);
				break;
			}
			catch (ExternalException)
			{
				try
				{
					IDataObject dataObject = Clipboard.GetDataObject();
					if (dataObject != null && dataObject.GetDataPresent(DataFormats.StringFormat) && dataObject.GetData(DataFormats.StringFormat) as string == stText)
					{
						break;
					}
				}
				catch
				{
				}
				Thread.Sleep(100);
			}
		}
	}

	public void Paste()
	{
		try
		{
			IDataObject dataObject = Clipboard.GetDataObject();
			if (dataObject == null || !dataObject.GetDataPresent(DataFormats.StringFormat))
			{
				return;
			}
			string text = dataObject.GetData(DataFormats.StringFormat) as string;
			if (text == null)
			{
				return;
			}
			if (text.StartsWith("<html><body><table>"))
			{
				text = ConvertTabularHtmloFormatToExcel(text);
			}
			int num = CaretLine;
			int num2 = 0;
			Selection selectionAtOffset = GetSelectionAtOffset(CaretPosition);
			if (selectionAtOffset != null && selectionAtOffset is RectSelection)
			{
				num = selectionAtOffset.StartLine;
				num2 = selectionAtOffset.EndLine - selectionAtOffset.StartLine + 1;
			}
			if (_selection.Count != 0)
			{
				SelectedText = null;
			}
			if (text.EndsWith("\0BLOCKSELECTION") || (!text.Contains("\0BLOCKSELECTION") && selectionAtOffset != null && selectionAtOffset is RectSelection))
			{
				try
				{
					_buffer.BeginCompoundAction();
					if (text.EndsWith("\0BLOCKSELECTION"))
					{
						text = text.Substring(0, text.Length - "\0BLOCKSELECTION".Length);
					}
					string[] array = text.Replace("\r\n", "\n").Replace("\r", "\n").Split('\n');
					int virtualWidth = _buffer.GetVirtualWidth(CaretLine, CaretPosition - _buffer.GetLineStartOffset(CaretLine));
					if (selectionAtOffset != null && selectionAtOffset is RectSelection)
					{
						string[] array2 = new string[num2];
						int num3 = 0;
						for (int i = 0; i < array.Length; i++)
						{
							num3 = ((num3 < array[i].Length) ? array[i].Length : num3);
						}
						for (int j = 0; j < array2.Length; j++)
						{
							if (j < array.Length)
							{
								array2[j] = array[j].PadRight(num3, ' ');
							}
							else
							{
								array2[j] = "";
							}
						}
						for (int k = num; k < num + array2.Length; k++)
						{
							if (k >= _buffer.LineCount)
							{
								_buffer.Insert(_buffer.Length, "\n");
							}
							_buffer.InsertAtColumn(k, virtualWidth, array2[k - num]);
						}
						SelectNone();
						if (selectionAtOffset.Start < selectionAtOffset.End)
						{
							MoveCaretPosition(selectionAtOffset.Start);
						}
						else
						{
							MoveCaretPosition(selectionAtOffset.End);
						}
					}
					else
					{
						for (int l = num; l < num + array.Length; l++)
						{
							if (l >= _buffer.LineCount)
							{
								_buffer.Insert(_buffer.Length, "\n");
							}
							_buffer.InsertAtColumn(l, virtualWidth, array[l - num]);
						}
					}
					return;
				}
				finally
				{
					_buffer.EndCompoundAction();
				}
			}
			_buffer.Insert(CaretPosition, text, mergeAction: false);
		}
		catch
		{
		}
	}

	public void UpdateScrollBars()
	{
		if (_nVisibleLineCount != 0)
		{
			int num = _fvm.VirtualLineCount;
			if (_properties.Wrap == Wrap.Soft)
			{
				num += _nVisibleLineCount - 1;
			}
			if (num < _nFirstLine + _nVisibleLineCount)
			{
				int num2 = Math.Max(0, num - _nVisibleLineCount);
				if (num2 != _nFirstLine)
				{
					FirstLine = num2;
					return;
				}
			}
			SetVertScrollBarValues(_nFirstLine, _nVisibleLineCount, 0, num - 1);
		}
		int num3 = _textArea.Width;
		if (num3 != 0)
		{
			_nMaxHorizontalScrollWidth = 0;
			_textArea.Repaint();
			_horzScrollBar.SmallChange = Math.Max(1, num3 / 20);
			_horzScrollBar.LargeChange = num3 / 2;
		}
		UpdateZoomBottonsBounds();
	}

	private void UpdateZoomBottonsBounds()
	{
		_zoomButton.Bounds = ZoomButtonBounds;
		_zoomValue.Bounds = ZoomValueBounds;
	}

	public void ScrollUpLine()
	{
		if (_nFirstLine > 0)
		{
			FirstLine = _nFirstLine - 1;
		}
	}

	public void ScrollUpPage()
	{
		if (_nFirstLine <= 0)
		{
			return;
		}
		int num;
		if (_properties.Wrap == Wrap.Soft)
		{
			num = _nFirstLine;
			int num2 = 0;
			while (--num >= 0)
			{
				int num3 = _chunkCache.GetLineInfosForPhysicalLine(num).Length;
				if (num2 + num3 >= _nVisibleLineCount)
				{
					break;
				}
				num2 += num3;
			}
		}
		else
		{
			num = _nFirstLine - _nVisibleLineCount;
		}
		FirstLine = num;
	}

	public void ScrollDownLine()
	{
		int virtualLineCount = _fvm.VirtualLineCount;
		if ((_properties.Wrap == Wrap.Soft && _nFirstLine + 1 < virtualLineCount) || _nFirstLine + _nVisibleLineCount < virtualLineCount)
		{
			FirstLine = _nFirstLine + 1;
		}
	}

	public void ScrollDownPage()
	{
		int virtualLineCount = _fvm.VirtualLineCount;
		if ((_properties.Wrap == Wrap.Soft && _nFirstLine + 1 < virtualLineCount) || _nFirstLine + _nVisibleLineCount < virtualLineCount)
		{
			FirstLine = _fvm.PhysicalToVirtual(_nLastPhysicalLine);
		}
	}

	public void ScrollToCaret(bool bDoElectricScroll)
	{
		ScrollTo(_nCaretLine, _nCaret - _buffer.GetLineStartOffset(_nCaretLine), bDoElectricScroll);
	}

	public void ScrollTo(int nLine, int nOffset, bool bDoElectricScroll)
	{
		int lineLength = _buffer.GetLineLength(nLine);
		int dx = 0;
		int electricBorders = _properties.ElectricBorders;
		if (nOffset > lineLength)
		{
			dx = _nCharWidth * (nOffset - lineLength);
			nOffset = lineLength;
		}
		int num = 0;
		if (bDoElectricScroll && _nVisibleLineCount > 2 * electricBorders)
		{
			num = electricBorders;
		}
		if (_nVisibleLineCount == 0)
		{
			FirstLine = _fvm.PhysicalToVirtual(Math.Max(0, nLine - electricBorders));
			return;
		}
		int num2 = FindScreenLineByOffset(_buffer.GetLineStartOffset(nLine) + nOffset);
		object obj = null;
		if (num2 != -1)
		{
			int lineHeight = _textArea.LineHeight;
			int num3 = ((_nFirstLine != 0) ? (lineHeight * num) : 0);
			int num4 = ((_nVisibleLineCount + _nFirstLine != _fvm.VirtualLineCount) ? (lineHeight * num) : 0);
			Rectangle rectangle = new Rectangle(0, num3, _textArea.Width - 5, _nVisibleLineCount * lineHeight - num3 - num4);
			obj = OffsetToXY(nLine, nOffset);
			((Point)obj).Offset(dx, 0);
			if (rectangle.Contains((Point)obj))
			{
				return;
			}
		}
		if (nLine - 1 == LastPhysicalLine)
		{
			int num5 = _chunkCache.GetLineInfosForPhysicalLine(_nLastPhysicalLine).Length + _chunkCache.GetLineInfosForPhysicalLine(_nLastPhysicalLine + 1).Length + num;
			while (num5 > 0)
			{
				num5 -= _chunkCache.GetLineInfosForPhysicalLine(_nFirstPhysicalLine).Length;
				_nFirstLine++;
				_nFirstPhysicalLine = _fvm.GetNextVisibleLine(_nFirstPhysicalLine);
			}
		}
		else if (num2 == -1)
		{
			if (nLine == _nLastPhysicalLine)
			{
				int num6 = _chunkCache.GetLineInfosForPhysicalLine(_nLastPhysicalLine).Length + num;
				while (num6 > 0)
				{
					num6 -= _chunkCache.GetLineInfosForPhysicalLine(_nFirstPhysicalLine).Length;
					_nFirstLine++;
					int nextVisibleLine = _fvm.GetNextVisibleLine(_nFirstPhysicalLine);
					if (nextVisibleLine == -1)
					{
						break;
					}
					_nFirstPhysicalLine = nextVisibleLine;
				}
			}
			int num7 = _fvm.PhysicalToVirtual(nLine);
			if (num7 == _nFirstLine - 1)
			{
				_nFirstLine = Math.Max(0, _nFirstLine - num - 1);
				_nFirstPhysicalLine = _fvm.VirtualToPhysical(_nFirstLine);
			}
			else if (_properties.Wrap != Wrap.Soft && num7 >= _fvm.VirtualLineCount - _nVisibleLineCount / 2)
			{
				_nFirstLine = _fvm.VirtualLineCount - _nVisibleLineCount;
				if (_nFirstLine < 0)
				{
					_nFirstLine = 0;
				}
				_nFirstPhysicalLine = _fvm.VirtualToPhysical(_nFirstLine);
			}
			else
			{
				_nFirstPhysicalLine = nLine;
				int num8 = 0;
				while (true)
				{
					if (_fvm.IsLineVisible(_nFirstPhysicalLine))
					{
						int num9 = _chunkCache.GetLineInfosForPhysicalLine(_nFirstPhysicalLine).Length;
						if (num8 + num9 > _nVisibleLineCount / 2)
						{
							break;
						}
						num8 += num9;
					}
					int prevVisibleLine = _fvm.GetPrevVisibleLine(_nFirstPhysicalLine);
					if (prevVisibleLine == -1)
					{
						break;
					}
					_nFirstPhysicalLine = prevVisibleLine;
				}
				_nFirstLine = _fvm.PhysicalToVirtual(_nFirstPhysicalLine);
			}
		}
		else if (num2 < num && _nFirstLine != 0)
		{
			int num10 = num - num2;
			while (num10 > 0 && _nFirstLine > 0)
			{
				num10 -= _chunkCache.GetLineInfosForPhysicalLine(_nFirstPhysicalLine).Length;
				_nFirstLine--;
				_nFirstPhysicalLine = _fvm.GetPrevVisibleLine(_nFirstPhysicalLine);
			}
		}
		else if (num2 >= _nVisibleLineCount - num)
		{
			int num11 = num - _nVisibleLineCount + num2 + 1;
			while (num11 > 0 && _nFirstLine <= _fvm.VirtualLineCount)
			{
				num11 -= _chunkCache.GetLineInfosForPhysicalLine(_nFirstPhysicalLine).Length;
				_nFirstLine++;
				_nFirstPhysicalLine = _fvm.GetNextVisibleLine(_nFirstPhysicalLine);
			}
		}
		_chunkCache.SetFirstLine(_nFirstLine, _nFirstPhysicalLine, bBufferSwitch: false);
		RecalculateLastPhysicalLine();
		if (obj == null)
		{
			obj = OffsetToXY(nLine, nOffset);
			if (obj == null)
			{
				return;
			}
			((Point)obj).Offset(dx, 0);
		}
		if (((Point)obj).X < 0)
		{
			_nHorizontalOffset = Math.Min(0, _nHorizontalOffset - ((Point)obj).X + _nCharWidth + 5);
		}
		else if (((Point)obj).X >= _textArea.Width - _nCharWidth - 5)
		{
			_nHorizontalOffset += _textArea.Width - ((Point)obj).X - _nCharWidth - 5;
		}
		UpdateScrollBars();
		UpdateQuickTip(query: false);
		_textArea.Repaint();
		_margin.Repaint();
		FireScrollEvent(bVertical: true);
		FireScrollEvent(bVertical: false);
	}

	public int FindPhysicalLineByScreenLine(int nScreenLine)
	{
		_chunkCache.UpdateChunksUpTo(nScreenLine);
		return _chunkCache.LineInfo[nScreenLine].PhysicalLine;
	}

	public int FindScreenLineByPhysicalLine(int physicalLine)
	{
		LineInfo[] lineInfo = _chunkCache.LineInfo;
		if (lineInfo == null)
		{
			return -1;
		}
		for (int i = 0; i < lineInfo.Length; i++)
		{
			if (lineInfo[i].PhysicalLine == physicalLine)
			{
				return i;
			}
		}
		return -1;
	}

	public int FindScreenLineByOffset(int nOffset)
	{
		int nLine = _buffer.FindLineByOffset(nOffset);
		nOffset -= _buffer.GetLineStartOffset(nLine);
		return _chunkCache.FindScreenLineByOffset(nLine, nOffset);
	}

	public int GetScreenLineStartOffset(int nLine)
	{
		_chunkCache.UpdateChunksUpTo(nLine);
		LineInfo lineInfo = _chunkCache.LineInfo[nLine];
		if (lineInfo.PhysicalLine == -1)
		{
			return -1;
		}
		return _buffer.GetLineStartOffset(lineInfo.PhysicalLine) + lineInfo.Offset;
	}

	public int GetScreenLineEndOffset(int nLine)
	{
		_chunkCache.UpdateChunksUpTo(nLine);
		LineInfo lineInfo = _chunkCache.LineInfo[nLine];
		if (lineInfo.PhysicalLine == -1)
		{
			return -1;
		}
		return _buffer.GetLineStartOffset(lineInfo.PhysicalLine) + lineInfo.Offset + lineInfo.Length;
	}

	public int XYToOffset(int x, int y)
	{
		return XYToOffset(x, y, bRound: true);
	}

	private int XYToOffsetWhenSingleDrag(int x, int y, bool bRound)
	{
		IInlineTextBox hitInlineTextBox;
		int hitInlineTextBoxLeft;
		return XYToOffsetWhenSingleDrag(x, y, bRound, out hitInlineTextBox, out hitInlineTextBoxLeft, out hitInlineTextBoxLeft);
	}

	public int XYToOffset(int x, int y, bool bRound)
	{
		IInlineTextBox hitInlineTextBox;
		int hitInlineTextBoxLeft;
		return XYToOffset(x, y, bRound, out hitInlineTextBox, out hitInlineTextBoxLeft, out hitInlineTextBoxLeft);
	}

	public int XYToOffset(int x, int y, bool bRound, out IInlineTextBox hitInlineTextBox, out int hitInlineTextBoxLeft, out int hitInlineTextBoxWidth)
	{
		int lineHeight = _textArea.LineHeight;
		int num = y / lineHeight;
		if (num < 0 || num > _nVisibleLineCount)
		{
			hitInlineTextBox = null;
			hitInlineTextBoxLeft = 0;
			hitInlineTextBoxWidth = 0;
			return -1;
		}
		_chunkCache.UpdateChunksUpTo(num);
		LineInfo lineInfo = _chunkCache.LineInfo[num];
		if (!lineInfo.ChunksValid)
		{
			hitInlineTextBox = null;
			hitInlineTextBoxLeft = 0;
			hitInlineTextBoxWidth = 0;
			return -1;
		}
		if (lineInfo.PhysicalLine == -1)
		{
			hitInlineTextBox = null;
			hitInlineTextBoxLeft = 0;
			hitInlineTextBoxWidth = 0;
			return _buffer.GetLineEndOffset(_fvm.LastVisibleLine) - 1;
		}
		int num2 = Chunk.XToOffset(lineInfo.Chunks, x - _nHorizontalOffset, bRound, out hitInlineTextBox, out hitInlineTextBoxLeft, out hitInlineTextBoxWidth);
		if (num2 == -1 || num2 == lineInfo.Offset + lineInfo.Length)
		{
			num2 = lineInfo.Offset + lineInfo.Length - 1;
		}
		return _buffer.GetLineStartOffset(lineInfo.PhysicalLine) + num2;
	}

	private int XYToOffsetWhenSingleDrag(int x, int y, bool bRound, out IInlineTextBox hitInlineTextBox, out int hitInlineTextBoxLeft, out int hitInlineTextBoxWidth)
	{
		int lineHeight = _textArea.LineHeight;
		int num = y / lineHeight;
		if (num < 0 || num > _nVisibleLineCount)
		{
			hitInlineTextBox = null;
			hitInlineTextBoxLeft = 0;
			hitInlineTextBoxWidth = 0;
			return -1;
		}
		_chunkCache.UpdateChunksUpTo(num);
		LineInfo lineInfo = _chunkCache.LineInfo[num];
		if (!lineInfo.ChunksValid)
		{
			hitInlineTextBox = null;
			hitInlineTextBoxLeft = 0;
			hitInlineTextBoxWidth = 0;
			return -1;
		}
		if (lineInfo.PhysicalLine == -1)
		{
			hitInlineTextBox = null;
			hitInlineTextBoxLeft = 0;
			hitInlineTextBoxWidth = 0;
			return _buffer.GetLineEndOffset(_fvm.LastVisibleLine) - 1;
		}
		int num2 = Chunk.XToOffset(lineInfo.Chunks, x - _nHorizontalOffset, bRound, out hitInlineTextBox, out hitInlineTextBoxLeft, out hitInlineTextBoxWidth);
		if (num2 == -1 || num2 == lineInfo.Offset + lineInfo.Length)
		{
			num2 = lineInfo.Offset + lineInfo.Length - 1;
		}
		return _buffer.GetLineStartOffset(lineInfo.PhysicalLine) + num2;
	}

	private int XToOffset(int nLine, int x)
	{
		x -= _nHorizontalOffset;
		int num = Chunk.XToOffset(_chunkCache.LineToChunkList(nLine), x, bRound: true);
		if (num == -1)
		{
			num = _buffer.GetLineLength(nLine);
		}
		return num;
	}

	public object OffsetToXY(int nOffset)
	{
		int nLine = _buffer.FindLineByOffset(nOffset);
		nOffset -= _buffer.GetLineStartOffset(nLine);
		return OffsetToXY(nLine, nOffset);
	}

	public object OffsetToXY(int nLine, int nOffset)
	{
		int num = _chunkCache.FindScreenLineByOffset(nLine, nOffset);
		if (num == -1)
		{
			return default(Point);
		}
		Point point = default(Point);
		point.Y = num * _textArea.LineHeight;
		_chunkCache.UpdateChunksUpTo(num);
		LineInfo lineInfo = _chunkCache.LineInfo[num];
		point.X = _nHorizontalOffset + Chunk.OffsetToX(lineInfo.Chunks, nOffset);
		return point;
	}

	public void InvalidateScreenLineRange(int nStart, int nEnd)
	{
		if (_textArea == null || _margin == null)
		{
			return;
		}
		if (_chunkCache.GetAndResetNeedFullRepaint())
		{
			RecalculateLastPhysicalLine();
			_textArea.Repaint();
			_margin.Repaint();
			return;
		}
		if (nStart > nEnd)
		{
			int num = nStart;
			nStart = nEnd;
			nEnd = num;
		}
		int num2 = nStart * _textArea.LineHeight;
		int nHeight = (nEnd - nStart + 1) * _textArea.LineHeight;
		_textArea.Repaint(0, num2, _textArea.Width, nHeight);
		_margin.Repaint(0, num2, _margin.Width, nHeight);
	}

	public void InvalidateLine(int nLine)
	{
		if (nLine < _nFirstPhysicalLine || nLine > _nLastPhysicalLine || !_fvm.IsLineVisible(nLine))
		{
			return;
		}
		int num = -1;
		int num2 = -1;
		for (int i = 0; i <= _nVisibleLineCount; i++)
		{
			_chunkCache.UpdateChunksUpTo(i);
			if (_chunkCache.LineInfo == null)
			{
				break;
			}
			LineInfo lineInfo = _chunkCache.LineInfo[i];
			if ((lineInfo.PhysicalLine >= nLine || lineInfo.PhysicalLine == -1) && num == -1)
			{
				num = i;
			}
			if ((lineInfo.PhysicalLine >= nLine && lineInfo.LastSubregion) || lineInfo.PhysicalLine == -1)
			{
				num2 = i;
				break;
			}
		}
		if (_chunkCache.GetAndResetNeedFullRepaint())
		{
			RecalculateLastPhysicalLine();
			num2 = _nVisibleLineCount;
		}
		else if (num2 == -1)
		{
			num2 = _nVisibleLineCount;
		}
		InvalidateScreenLineRange(num, num2);
	}

	public void InvalidateLineRange(int nStart, int nEnd)
	{
		if (nStart > nEnd)
		{
			int num = nStart;
			nStart = nEnd;
			nEnd = num;
		}
		if (nStart > _nLastPhysicalLine || nEnd < _nFirstPhysicalLine)
		{
			return;
		}
		int num2 = -1;
		int num3 = -1;
		for (int i = 0; i <= _nVisibleLineCount; i++)
		{
			_chunkCache.UpdateChunksUpTo(i);
			LineInfo lineInfo = _chunkCache.LineInfo[i];
			if ((lineInfo.PhysicalLine >= nStart || lineInfo.PhysicalLine == -1) && num2 == -1)
			{
				num2 = i;
			}
			if ((lineInfo.PhysicalLine >= nEnd && lineInfo.LastSubregion) || lineInfo.PhysicalLine == -1)
			{
				num3 = i;
				break;
			}
		}
		if (num2 == -1)
		{
			num2 = 0;
		}
		if (_chunkCache.GetAndResetNeedFullRepaint())
		{
			RecalculateLastPhysicalLine();
			num3 = _nVisibleLineCount;
		}
		else if (num3 == -1)
		{
			num3 = _nVisibleLineCount;
		}
		InvalidateScreenLineRange(num2, num3);
	}

	public void InvalidateSelectedLines()
	{
		InvalidateLine(_nCaretLine);
		for (int i = 0; i < _selection.Count; i++)
		{
			Selection selection = _selection[i];
			InvalidateLineRange(selection.StartLine, selection.EndLine);
		}
	}

	public void SelectAll()
	{
		SetSelection(new RangeSelection(0, _buffer.Length));
		MoveCaretPosition(_buffer.Length, bDoElectricScroll: true);
	}

	public void SelectLine()
	{
		int lineStartOffset = _buffer.GetLineStartOffset(_nCaretLine);
		int num = _buffer.GetLineEndOffset(_nCaretLine) - 1;
		Selection selection = new RangeSelection(lineStartOffset, num);
		if (_bMultiSelect)
		{
			AddToSelection(selection);
		}
		else
		{
			SetSelection(selection);
		}
		MoveCaretPosition(num);
	}

	public void SelectParagraph()
	{
		if (_buffer.GetLineLength(_nCaretLine) != 0)
		{
			int num = _nCaretLine;
			int i = _nCaretLine;
			while (num >= 0 && _buffer.GetLineLength(num) != 0)
			{
				num--;
			}
			for (; i < _buffer.LineCount && _buffer.GetLineLength(i) != 0; i++)
			{
			}
			int lineStartOffset = _buffer.GetLineStartOffset(num + 1);
			int num2 = _buffer.GetLineEndOffset(i - 1) - 1;
			Selection selection = new RangeSelection(lineStartOffset, num2);
			if (_bMultiSelect)
			{
				AddToSelection(selection);
			}
			else
			{
				SetSelection(selection);
			}
			MoveCaretPosition(num2);
		}
	}

	public void SelectWord()
	{
		if (_buffer.GetLineLength(_nCaretLine) != 0)
		{
			int lineStartOffset = _buffer.GetLineStartOffset(_nCaretLine);
			int num = _nCaret - lineStartOffset;
			string lineText = _buffer.GetLineText(_nCaretLine);
			if (num == _buffer.GetLineLength(_nCaretLine))
			{
				num--;
			}
			string noWordSep = _buffer.TokenMarker.NoWordSep;
			int num2 = TextUtilities.FindWordStart(lineText, num, noWordSep);
			int num3 = TextUtilities.FindWordEnd(lineText, num + 1, noWordSep);
			Selection selection = new RangeSelection(lineStartOffset + num2, lineStartOffset + num3);
			if (_bMultiSelect)
			{
				AddToSelection(selection);
			}
			else
			{
				SetSelection(selection);
			}
			MoveCaretPosition(lineStartOffset + num3);
		}
	}

	public void SelectToMatchingBracket()
	{
		int lineStartOffset = _buffer.GetLineStartOffset(_nCaretLine);
		int num = _nCaret - lineStartOffset;
		MyTextUtilities.FindMatchingBlocks(this, _nCaretLine, num - 1, bCancelIfTooSlow: false, out var nBracketOffset, out var nBracketLength);
		if (nBracketOffset >= 0)
		{
			Token token = GetToken(_nCaretLine, num - 1) ?? GetToken(_nCaretLine, num);
			int nStart = ((token == null) ? _nCaret : (lineStartOffset + token.Offset));
			int nEnd = nBracketOffset + nBracketLength;
			int nNewCaret = nBracketOffset;
			if (_nCaret > nBracketOffset)
			{
				nStart = nBracketOffset;
				nEnd = ((token == null) ? _nCaret : (lineStartOffset + token.Offset + token.Length));
				nNewCaret = nBracketOffset + nBracketLength;
			}
			Selection selection = new RangeSelection(nStart, nEnd);
			if (_bMultiSelect)
			{
				AddToSelection(selection);
			}
			else
			{
				SetSelection(selection);
			}
			MoveCaretPosition(nNewCaret);
		}
	}

	public void InvertSelection()
	{
		Selection[] array = new Selection[_selection.Count + 1];
		int nStart = 0;
		for (int i = 0; i < _selection.Count; i++)
		{
			Selection selection = _selection[i];
			array[i] = new RangeSelection(nStart, selection.Start);
			nStart = selection.End;
		}
		array[_selection.Count] = new RangeSelection(nStart, _buffer.Length);
		Selection = array;
	}

	public void SetSelection(Selection selection)
	{
		InvalidateSelectedLines();
		_selection.Clear();
		if (selection != null)
		{
			_AddToSelection(selection);
		}
		FireCaretEvent();
	}

	public void SelectNone()
	{
		Selection = null;
	}

	public void AddToSelection(Selection[] selection)
	{
		if (selection != null)
		{
			foreach (Selection addMe in selection)
			{
				_AddToSelection(addMe);
			}
		}
		InvalidateLine(_nCaretLine);
		FireCaretEvent();
	}

	public void AddToSelection(Selection selection)
	{
		_AddToSelection(selection);
		InvalidateLine(_nCaretLine);
		FireCaretEvent();
	}

	public Selection GetSelectionAtOffset(int nOffset)
	{
		foreach (Selection item in _selection)
		{
			if (nOffset >= item.Start && nOffset <= item.End)
			{
				return item;
			}
		}
		return null;
	}

	public void RemoveFromSelection(Selection selection)
	{
		_selection.Remove(selection);
		InvalidateLineRange(selection.StartLine, selection.EndLine);
		InvalidateLine(_nCaretLine);
		FireCaretEvent();
	}

	public void RemoveFromSelection(int nOffset)
	{
		Selection selectionAtOffset = GetSelectionAtOffset(nOffset);
		if (selectionAtOffset != null)
		{
			_selection.Remove(selectionAtOffset);
			InvalidateLineRange(selectionAtOffset.StartLine, selectionAtOffset.EndLine);
			InvalidateLine(_nCaretLine);
			FireCaretEvent();
		}
	}

	public void ResizeSelection(int nOffset, int nEnd, int nExtraEndVirt, bool bRect)
	{
		Selection selectionAtOffset = GetSelectionAtOffset(nOffset);
		if (selectionAtOffset != null)
		{
			_selection.Remove(selectionAtOffset);
			InvalidateLineRange(selectionAtOffset.StartLine, selectionAtOffset.EndLine);
		}
		bool flag = false;
		if (nEnd < nOffset)
		{
			int num = nOffset;
			nOffset = nEnd;
			nEnd = num;
			flag = true;
		}
		Selection addMe;
		if (bRect)
		{
			RectSelection rectSelection = new RectSelection(nOffset, nEnd);
			if (flag)
			{
				rectSelection.ExtraStartVirt = nExtraEndVirt;
			}
			else
			{
				rectSelection.ExtraEndVirt = nExtraEndVirt;
			}
			addMe = rectSelection;
		}
		else
		{
			addMe = new RangeSelection(nOffset, nEnd);
		}
		_AddToSelection(addMe);
		FireCaretEvent();
	}

	public void ExtendSelection(int nOffset, int nEnd)
	{
		Selection selectionAtOffset = GetSelectionAtOffset(nOffset);
		if (selectionAtOffset != null)
		{
			_selection.Remove(selectionAtOffset);
			InvalidateLineRange(selectionAtOffset.StartLine, selectionAtOffset.EndLine);
			if (nOffset == selectionAtOffset.Start)
			{
				nOffset = nEnd;
				nEnd = selectionAtOffset.End;
			}
			else if (nOffset == selectionAtOffset.End)
			{
				nOffset = selectionAtOffset.Start;
			}
		}
		if (nEnd < nOffset)
		{
			int num = nEnd;
			nEnd = nOffset;
			nOffset = num;
		}
		_AddToSelection(new RangeSelection(nOffset, nEnd));
		FireCaretEvent();
	}

	public string GetSelectedText(Selection selection)
	{
		LStringBuilder lStringBuilder = new LStringBuilder();
		selection.GetText(_buffer, lStringBuilder);
		return lStringBuilder.ToString();
	}

	public string GetSelectedText(string stSeparator)
	{
		if (_selection.Count == 0)
		{
			return null;
		}
		LStringBuilder lStringBuilder = new LStringBuilder();
		for (int i = 0; i < _selection.Count; i++)
		{
			if (i != 0)
			{
				lStringBuilder.Append(stSeparator);
			}
			_selection[i].GetText(_buffer, lStringBuilder);
		}
		return lStringBuilder.ToString();
	}

	public void SetSelectedText(Selection selection, string stText)
	{
		if (!_buffer.Modifiable)
		{
			throw new InvalidOperationException(Strings.TextCannotBeModified);
		}
		try
		{
			_buffer.BeginCompoundAction();
			int nNewCaret = selection.SetText(_buffer, stText);
			MoveCaretPosition(nNewCaret);
		}
		finally
		{
			_buffer.EndCompoundAction();
		}
	}

	public void BlinkCaret()
	{
		if (_properties.CaretBlink)
		{
			_bBlink = !_bBlink;
			InvalidateLine(_nCaretLine);
		}
		else
		{
			_bBlink = true;
		}
	}

	public void CenterCaret()
	{
		int screenLineStartOffset = GetScreenLineStartOffset(_nVisibleLineCount / 2);
		if (screenLineStartOffset != -1)
		{
			CaretPosition = screenLineStartOffset;
		}
	}

	public void SetCaretPosition(int nNewCaret, bool bDoElectricScroll)
	{
		_selection.Clear();
		InvalidateSelectedLines();
		MoveCaretPosition(nNewCaret, bDoElectricScroll);
	}

	public void MoveCaretPosition(int nNewCaret)
	{
		MoveCaretPosition(nNewCaret, bDoElectricScroll: true);
	}

	public void MoveCaretPosition(int nNewCaret, bool bDoElectricScroll)
	{
		if (MoveCaretPositionDelayNotifyLineChangeCommitted(nNewCaret, bDoElectricScroll))
		{
			NotifyLineChangeCommitted();
		}
	}

	private void MoveCaretPositionWhenSingleDrag(int nNewCaret, bool bDoElectricScroll)
	{
		if (MoveCaretPositionDelayNotifyLineChangeCommitted(nNewCaret, bDoElectricScroll, isSingleDrag: true))
		{
			NotifyLineChangeCommitted();
		}
	}

	private bool MoveCaretPositionDelayNotifyLineChangeCommitted(int nNewCaret, bool bDoElectricScroll, bool isSingleDrag = false)
	{
		if (nNewCaret < 0)
		{
			nNewCaret = 0;
		}
		if (nNewCaret > _buffer.Length)
		{
			nNewCaret = _buffer.Length;
		}
		if (_nCaret == nNewCaret)
		{
			FinishCaretUpdate(bDoElectricScroll, bFireCaretEvent: false, isSingleDrag);
		}
		else
		{
			int num = _buffer.FindLineByOffset(nNewCaret);
			_nMagicCaret = -1;
			if (_nCaretLine == num)
			{
				if (_nCaretScreenLine != -1)
				{
					InvalidateScreenLineRange(_nCaretScreenLine, _nCaretScreenLine);
				}
			}
			else
			{
				int num2 = _chunkCache.FindScreenLineByOffset(num, nNewCaret - _buffer.GetLineStartOffset(num));
				if (_nCaretScreenLine == -1)
				{
					InvalidateScreenLineRange(num2, num2);
				}
				else
				{
					InvalidateScreenLineRange(_nCaretScreenLine, num2);
				}
				_nCaretScreenLine = num2;
			}
			_nCaret = nNewCaret;
			_nCaretLine = num;
			FinishCaretUpdate(bDoElectricScroll, bFireCaretEvent: true);
		}
		if (_nRecentlyChangedLine >= 0 && _nRecentlyChangedLine < Buffer.LineCount)
		{
			return _nRecentlyChangedLine != _nCaretLine;
		}
		return false;
	}

	public void GotoNextCharacter(bool bSelect, bool bRect)
	{
		Selection selectionAtOffset = GetSelectionAtOffset(_nCaret);
		if (selectionAtOffset != null && selectionAtOffset is RectSelection && !bSelect)
		{
			int lineStartOffset = _buffer.GetLineStartOffset(selectionAtOffset.StartLine);
			int num = selectionAtOffset.Start - lineStartOffset;
			int num2 = selectionAtOffset.GetEnd(_buffer, selectionAtOffset.StartLine) - selectionAtOffset.GetStart(_buffer, selectionAtOffset.StartLine);
			if (CaretPosition + 1 <= _buffer.GetLineStartOffset(CaretLine) + num + num2)
			{
				MoveCaretPosition(CaretPosition + 1, bDoElectricScroll: true);
			}
		}
		else
		{
			if (HandleSelectionModeSwitchForward(bSelect) || _nCaret == _buffer.Length)
			{
				return;
			}
			int num3;
			if (_nCaret == _buffer.GetLineEndOffset(_nCaretLine) - 1)
			{
				int nextVisibleLine = _fvm.GetNextVisibleLine(_nCaretLine);
				if (nextVisibleLine == -1)
				{
					return;
				}
				num3 = _buffer.GetLineStartOffset(nextVisibleLine);
			}
			else
			{
				num3 = _nCaret + 1;
			}
			bool moveCaret = true;
			if (bSelect)
			{
				if (bRect)
				{
					Selection selection = _selection.SingleOrDefault();
					if (selection != null)
					{
						RectSelection rectSelection = selection.CreateRectSelectionByMovingRight(_buffer, _nCaret, out moveCaret);
						if (rectSelection == null)
						{
							return;
						}
						SetSelection(rectSelection);
					}
					else
					{
						ExtendSelection(_nCaret, num3);
					}
				}
				else
				{
					ExtendSelection(_nCaret, num3);
				}
			}
			else if (!_bMultiSelect)
			{
				SelectNone();
			}
			if (moveCaret)
			{
				MoveCaretPosition(num3);
			}
		}
	}

	public void GotoNextLine(bool bSelect, bool bRect = false)
	{
		if (HandleSelectionModeSwitchForward(bSelect))
		{
			return;
		}
		LineInfo[] lineInfosForPhysicalLine = _chunkCache.GetLineInfosForPhysicalLine(_nCaretLine);
		int nOffset = _nCaret - _buffer.GetLineStartOffset(_nCaretLine);
		int num = FindSubregionByOffset(nOffset, lineInfosForPhysicalLine);
		int num2 = _nMagicCaret;
		if (num2 == -1)
		{
			num2 = SubregionOffsetToX(lineInfosForPhysicalLine[num], nOffset);
		}
		int num3;
		if (num != lineInfosForPhysicalLine.Length - 1)
		{
			num3 = _buffer.GetLineStartOffset(_nCaretLine) + XToSubregionOffset(lineInfosForPhysicalLine[num + 1], num2, bRound: true);
		}
		else
		{
			int nextVisibleLine = _fvm.GetNextVisibleLine(_nCaretLine);
			if (nextVisibleLine == -1)
			{
				int num4 = _buffer.GetLineEndOffset(_nCaretLine) - 1;
				if (_nCaret == num4)
				{
					return;
				}
				num3 = num4;
			}
			else
			{
				lineInfosForPhysicalLine = _chunkCache.GetLineInfosForPhysicalLine(nextVisibleLine);
				num3 = _buffer.GetLineStartOffset(nextVisibleLine) + XToSubregionOffset(lineInfosForPhysicalLine[0], num2 + 1, bRound: true);
			}
		}
		bool moveCaret = true;
		if (bSelect)
		{
			if (bRect)
			{
				Selection selection = _selection.SingleOrDefault();
				if (selection == null)
				{
					int num5 = _buffer.FindLineByOffset(_nCaret);
					int nColumn = _nCaret - _buffer.GetLineStartOffset(num5);
					int virtualColumn = Buffer.GetVirtualColumn(num5, nColumn);
					selection = new RectSelection(_buffer, num5, virtualColumn, num5, virtualColumn);
				}
				RectSelection rectSelection = selection.CreateRectSelectionByMovingDown(_buffer, _nCaret, out moveCaret);
				if (rectSelection == null)
				{
					return;
				}
				SetSelection(rectSelection);
			}
			else
			{
				ExtendSelection(_nCaret, num3);
			}
		}
		else if (!_bMultiSelect)
		{
			SelectNone();
		}
		if (moveCaret)
		{
			MoveCaretPosition(num3);
		}
		_nMagicCaret = num2;
	}

	public void GotoNextPage(bool bSelect)
	{
		if (!HandleSelectionModeSwitchForward(bSelect))
		{
			int virtualLineCount = _fvm.VirtualLineCount;
			int nMagicCaret = _nMagicCaret;
			if (_nFirstLine + 2 * _nVisibleLineCount >= virtualLineCount - 1)
			{
				FirstLine = virtualLineCount - _nVisibleLineCount;
			}
			else
			{
				FirstLine = _nFirstLine + _nVisibleLineCount;
			}
			int nLine = _fvm.VirtualToPhysical(Math.Min(virtualLineCount - 1, _fvm.PhysicalToVirtual(_nCaretLine) + _nVisibleLineCount));
			int num = _buffer.GetLineStartOffset(nLine) + XToOffset(nLine, nMagicCaret + 1);
			if (bSelect)
			{
				ExtendSelection(_nCaret, num);
			}
			else if (!_bMultiSelect)
			{
				SelectNone();
			}
			MoveCaretPosition(num);
			_nMagicCaret = nMagicCaret;
		}
	}

	public void GotoNextParagraph(bool bSelect)
	{
		if (HandleSelectionModeSwitchForward(bSelect))
		{
			return;
		}
		int num = _buffer.Length;
		for (int i = _nCaretLine + 1; i < _buffer.LineCount; i++)
		{
			if (!_fvm.IsLineVisible(i))
			{
				continue;
			}
			string lineText = _buffer.GetLineText(i);
			bool flag = false;
			string text = lineText;
			foreach (char c in text)
			{
				if (c != '\t' && c != ' ')
				{
					flag = false;
				}
				if (flag)
				{
					break;
				}
			}
			if (!flag)
			{
				num = _buffer.GetLineStartOffset(i);
				break;
			}
		}
		if (bSelect)
		{
			ExtendSelection(_nCaret, num);
		}
		else if (!_bMultiSelect)
		{
			SelectNone();
		}
		MoveCaretPosition(num);
	}

	public void GotoNextWord(bool bSelect)
	{
		GotoNextWord(bSelect, bStdNextPrevWord: false);
	}

	public void GotoNextWord(bool bSelect, bool bStdNextPrevWord)
	{
		if (HandleSelectionModeSwitchForward(bSelect))
		{
			return;
		}
		int lineStartOffset = _buffer.GetLineStartOffset(_nCaretLine);
		int num = _nCaret - lineStartOffset;
		string lineText = _buffer.GetLineText(_nCaretLine);
		string noWordSep = _buffer.TokenMarker.NoWordSep;
		if (num == lineText.Length)
		{
			int nextVisibleLine = _fvm.GetNextVisibleLine(_nCaretLine);
			if (nextVisibleLine == -1)
			{
				return;
			}
			num = _buffer.GetLineStartOffset(nextVisibleLine);
		}
		else
		{
			num = TextUtilities.FindWordEnd(lineText, num + 1, noWordSep);
			if (bStdNextPrevWord)
			{
				while (num < lineText.Length && char.IsWhiteSpace(lineText[num]))
				{
					num = TextUtilities.FindWordEnd(lineText, num + 1, noWordSep);
				}
			}
			num += lineStartOffset;
		}
		if (bSelect)
		{
			ExtendSelection(_nCaret, num);
		}
		else if (!_bMultiSelect)
		{
			SelectNone();
		}
		MoveCaretPosition(num);
	}

	public void GotoPrevCharacter(bool bSelect, bool bRect)
	{
		Selection selectionAtOffset = GetSelectionAtOffset(_nCaret);
		if (selectionAtOffset != null && selectionAtOffset is RectSelection && !bSelect)
		{
			int lineStartOffset = _buffer.GetLineStartOffset(selectionAtOffset.StartLine);
			int num = selectionAtOffset.Start - lineStartOffset;
			selectionAtOffset.GetEnd(_buffer, selectionAtOffset.StartLine);
			selectionAtOffset.GetStart(_buffer, selectionAtOffset.StartLine);
			if (CaretPosition - 1 >= _buffer.GetLineStartOffset(CaretLine) + num)
			{
				MoveCaretPosition(CaretPosition - 1, bDoElectricScroll: true);
			}
		}
		else
		{
			if (HandleSelectionModeSwitchBackward(bSelect))
			{
				return;
			}
			int num2;
			if (_nCaret == _buffer.GetLineStartOffset(_nCaretLine))
			{
				int prevVisibleLine = _fvm.GetPrevVisibleLine(_nCaretLine);
				if (prevVisibleLine == -1)
				{
					return;
				}
				num2 = _buffer.GetLineEndOffset(prevVisibleLine) - 1;
			}
			else
			{
				num2 = _nCaret - 1;
			}
			bool moveCaret = true;
			if (bSelect)
			{
				if (bRect)
				{
					Selection selection = _selection.SingleOrDefault();
					if (selection != null)
					{
						RectSelection rectSelection = selection.CreateRectSelectionByMovingLeft(_buffer, _nCaret, out moveCaret);
						if (rectSelection == null)
						{
							if (moveCaret)
							{
								MoveCaretPosition(num2);
							}
							return;
						}
						SetSelection(rectSelection);
					}
					else
					{
						ExtendSelection(_nCaret, num2);
					}
				}
				else
				{
					ExtendSelection(_nCaret, num2);
				}
			}
			else if (!_bMultiSelect)
			{
				SelectNone();
			}
			if (moveCaret)
			{
				MoveCaretPosition(num2);
			}
		}
	}

	public void GotoPrevLine(bool bSelect, bool bRect)
	{
		if (HandleSelectionModeSwitchBackward(bSelect))
		{
			return;
		}
		LineInfo[] lineInfosForPhysicalLine = _chunkCache.GetLineInfosForPhysicalLine(_nCaretLine);
		int nOffset = _nCaret - _buffer.GetLineStartOffset(_nCaretLine);
		int num = FindSubregionByOffset(nOffset, lineInfosForPhysicalLine);
		int num2 = _nMagicCaret;
		if (num2 == -1)
		{
			num2 = SubregionOffsetToX(lineInfosForPhysicalLine[num], nOffset);
		}
		int num3;
		if (num != 0)
		{
			num3 = _buffer.GetLineStartOffset(_nCaretLine) + XToSubregionOffset(lineInfosForPhysicalLine[num - 1], num2, bRound: true);
		}
		else
		{
			int prevVisibleLine = _fvm.GetPrevVisibleLine(_nCaretLine);
			if (prevVisibleLine == -1)
			{
				int lineStartOffset = _buffer.GetLineStartOffset(_nCaretLine);
				if (_nCaret == lineStartOffset)
				{
					return;
				}
				num3 = lineStartOffset;
			}
			else
			{
				lineInfosForPhysicalLine = _chunkCache.GetLineInfosForPhysicalLine(prevVisibleLine);
				num3 = _buffer.GetLineStartOffset(prevVisibleLine) + XToSubregionOffset(lineInfosForPhysicalLine[lineInfosForPhysicalLine.Length - 1], num2 + 1, bRound: true);
			}
		}
		bool moveCaret = true;
		if (bSelect)
		{
			if (bRect)
			{
				Selection selection = _selection.SingleOrDefault();
				if (selection == null)
				{
					int num4 = _buffer.FindLineByOffset(_nCaret);
					int nColumn = _nCaret - _buffer.GetLineStartOffset(num4);
					int virtualColumn = Buffer.GetVirtualColumn(num4, nColumn);
					selection = new RectSelection(_buffer, num4, virtualColumn, num4, virtualColumn);
				}
				RectSelection rectSelection = selection.CreateRectSelectionByMovingUp(_buffer, _nCaret, out moveCaret);
				if (rectSelection == null)
				{
					return;
				}
				SetSelection(rectSelection);
			}
			else
			{
				ExtendSelection(_nCaret, num3);
			}
		}
		else if (!_bMultiSelect)
		{
			SelectNone();
		}
		if (moveCaret)
		{
			MoveCaretPosition(num3);
		}
		_nMagicCaret = num2;
	}

	public void GotoPrevPage(bool bSelect)
	{
		if (!HandleSelectionModeSwitchBackward(bSelect))
		{
			if (_nFirstLine < _nVisibleLineCount)
			{
				FirstLine = 0;
			}
			else
			{
				FirstLine = _nFirstLine - _nVisibleLineCount;
			}
			int nMagicCaret = _nMagicCaret;
			int nLine = _fvm.VirtualToPhysical(Math.Max(0, _fvm.PhysicalToVirtual(_nCaretLine) - _nVisibleLineCount));
			int num = _buffer.GetLineStartOffset(nLine) + XToOffset(nLine, nMagicCaret + 1);
			if (bSelect)
			{
				ExtendSelection(_nCaret, num);
			}
			else if (!_bMultiSelect)
			{
				SelectNone();
			}
			MoveCaretPosition(num);
			_nMagicCaret = nMagicCaret;
		}
	}

	public void GotoPrevParagraph(bool bSelect)
	{
		if (HandleSelectionModeSwitchBackward(bSelect))
		{
			return;
		}
		int num = 0;
		for (int num2 = _nCaretLine - 1; num2 >= 0; num2--)
		{
			if (_fvm.IsLineVisible(num2))
			{
				string lineText = _buffer.GetLineText(num2);
				bool flag = false;
				string text = lineText;
				foreach (char c in text)
				{
					if (c != '\t' && c != ' ')
					{
						flag = false;
					}
					if (flag)
					{
						break;
					}
				}
				if (!flag)
				{
					num = _buffer.GetLineEndOffset(num2) - 1;
					break;
				}
			}
		}
		if (bSelect)
		{
			ExtendSelection(_nCaret, num);
		}
		else if (!_bMultiSelect)
		{
			SelectNone();
		}
		MoveCaretPosition(num);
	}

	public void GotoPrevWord(bool bSelect)
	{
		GotoPrevWord(bSelect, bStdNextPrevWord: false);
	}

	public void GotoPrevWord(bool bSelect, bool bStdNextPrevWord)
	{
		if (HandleSelectionModeSwitchBackward(bSelect))
		{
			return;
		}
		int lineStartOffset = _buffer.GetLineStartOffset(_nCaretLine);
		int num = _nCaret - lineStartOffset;
		string lineText = _buffer.GetLineText(_nCaretLine);
		string noWordSep = _buffer.TokenMarker.NoWordSep;
		if (num == 0)
		{
			if (lineStartOffset == 0)
			{
				return;
			}
			int prevVisibleLine = _fvm.GetPrevVisibleLine(_nCaretLine);
			if (prevVisibleLine == -1)
			{
				return;
			}
			num = _buffer.GetLineEndOffset(prevVisibleLine) - 1;
		}
		else
		{
			num = TextUtilities.FindWordStart(lineText, num - 1, noWordSep);
			if (bStdNextPrevWord)
			{
				while (num > 0 && char.IsWhiteSpace(lineText[num]))
				{
					num = TextUtilities.FindWordStart(lineText, num - 1, noWordSep);
				}
			}
			num += lineStartOffset;
		}
		if (bSelect)
		{
			ExtendSelection(_nCaret, num);
		}
		else if (!_bMultiSelect)
		{
			SelectNone();
		}
		MoveCaretPosition(num);
	}

	public void SmartHome(bool bSelect)
	{
		Selection selectionAtOffset = GetSelectionAtOffset(_nCaret);
		if (selectionAtOffset != null && selectionAtOffset is RectSelection)
		{
			MoveCaretPosition(selectionAtOffset.Start, bDoElectricScroll: true);
			_nSubsequentHome = 0;
			return;
		}
		switch (_nSubsequentHome)
		{
		case 1:
			GotoStartOfWhitespace(bSelect);
			break;
		case 2:
			GotoStartOfLine(bSelect);
			break;
		default:
			GotoFirstVisibleLine(bSelect);
			break;
		}
	}

	public void SmartEnd(bool bSelect)
	{
		Selection selectionAtOffset = GetSelectionAtOffset(_nCaret);
		if (selectionAtOffset != null && selectionAtOffset is RectSelection)
		{
			MoveCaretPosition(selectionAtOffset.GetEnd(_buffer, selectionAtOffset.StartLine), bDoElectricScroll: true);
			_nSubsequentEnd = 0;
			return;
		}
		switch (_nSubsequentEnd)
		{
		case 1:
			GotoEndOfWhitespace(bSelect);
			break;
		case 2:
			GotoEndOfLine(bSelect);
			break;
		default:
			GotoLastVisibleLine(bSelect);
			break;
		}
	}

	public void GotoStartOfLine(bool bSelect)
	{
		if (!HandleSelectionModeSwitchBackward(bSelect))
		{
			Selection selectionAtOffset = GetSelectionAtOffset(_nCaret);
			int nLine = ((bSelect || selectionAtOffset == null) ? _nCaretLine : selectionAtOffset.StartLine);
			int lineStartOffset = _buffer.GetLineStartOffset(nLine);
			if (bSelect)
			{
				ExtendSelection(_nCaret, lineStartOffset);
			}
			else if (!_bMultiSelect)
			{
				SelectNone();
			}
			MoveCaretPosition(lineStartOffset);
		}
	}

	public void GotoEndOfLine(bool bSelect)
	{
		if (!HandleSelectionModeSwitchForward(bSelect))
		{
			Selection selectionAtOffset = GetSelectionAtOffset(_nCaret);
			int nLine = ((bSelect || selectionAtOffset == null) ? _nCaretLine : selectionAtOffset.EndLine);
			int num = _buffer.GetLineEndOffset(nLine) - 1;
			if (bSelect)
			{
				ExtendSelection(_nCaret, num);
			}
			else if (!_bMultiSelect)
			{
				SelectNone();
			}
			MoveCaretPosition(num);
		}
	}

	public void GotoStartOfWhitespace(bool bSelect)
	{
		if (HandleSelectionModeSwitchBackward(bSelect))
		{
			return;
		}
		Selection selectionAtOffset = GetSelectionAtOffset(_nCaret);
		int num;
		int nOffset;
		if (bSelect || selectionAtOffset == null)
		{
			num = _nCaretLine;
			nOffset = _nCaret - _buffer.GetLineStartOffset(num);
		}
		else
		{
			num = selectionAtOffset.StartLine;
			nOffset = selectionAtOffset.Start - _buffer.GetLineStartOffset(num);
		}
		LineInfo[] lineInfosForPhysicalLine = _chunkCache.GetLineInfosForPhysicalLine(num);
		int num2 = FindSubregionByOffset(nOffset, lineInfosForPhysicalLine);
		int num3;
		if (num2 == 0)
		{
			string lineText = _buffer.GetLineText(num);
			num3 = TextUtilities.GetLeadingWhitespace(lineText);
			if (num3 == lineText.Length)
			{
				num3 = 0;
			}
			num3 += _buffer.GetLineStartOffset(num);
		}
		else
		{
			num3 = _buffer.GetLineStartOffset(num) + lineInfosForPhysicalLine[num2].Offset;
		}
		if (bSelect)
		{
			ExtendSelection(_nCaret, num3);
		}
		else if (!_bMultiSelect)
		{
			SelectNone();
		}
		MoveCaretPosition(num3);
	}

	public void GotoEndOfWhitespace(bool bSelect)
	{
		if (HandleSelectionModeSwitchForward(bSelect))
		{
			return;
		}
		Selection selectionAtOffset = GetSelectionAtOffset(_nCaret);
		int num;
		int nOffset;
		if (bSelect || selectionAtOffset == null)
		{
			num = _nCaretLine;
			nOffset = _nCaret - _buffer.GetLineStartOffset(num);
		}
		else
		{
			num = selectionAtOffset.EndLine;
			nOffset = selectionAtOffset.End - _buffer.GetLineStartOffset(num);
		}
		LineInfo[] lineInfosForPhysicalLine = _chunkCache.GetLineInfosForPhysicalLine(num);
		int num2 = FindSubregionByOffset(nOffset, lineInfosForPhysicalLine);
		int num3;
		if (num2 == lineInfosForPhysicalLine.Length - 1)
		{
			string lineText = _buffer.GetLineText(num);
			num3 = lineText.Length - TextUtilities.GetTrailingWhitespace(lineText);
			if (num3 == 0)
			{
				num3 = lineText.Length;
			}
			num3 += _buffer.GetLineStartOffset(num);
		}
		else
		{
			num3 = _buffer.GetLineStartOffset(num) + lineInfosForPhysicalLine[num2].Offset + lineInfosForPhysicalLine[num2].Length - 1;
		}
		if (bSelect)
		{
			ExtendSelection(_nCaret, num3);
		}
		else if (!_bMultiSelect)
		{
			SelectNone();
		}
		MoveCaretPosition(num3);
	}

	public void GotoFirstVisibleLine(bool bSelect)
	{
		if (!HandleSelectionModeSwitchBackward(bSelect))
		{
			int nLine = ((_nFirstLine != 0) ? _properties.ElectricBorders : 0);
			int num = GetScreenLineStartOffset(nLine);
			if (num == -1)
			{
				num = _buffer.GetLineStartOffset(_fvm.FirstVisibleLine);
			}
			if (bSelect)
			{
				ExtendSelection(_nCaret, num);
			}
			else if (!_bMultiSelect)
			{
				SelectNone();
			}
			MoveCaretPosition(num);
		}
	}

	public void GotoLastVisibleLine(bool bSelect)
	{
		if (HandleSelectionModeSwitchForward(bSelect))
		{
			return;
		}
		int num;
		if (_nFirstLine + _nVisibleLineCount >= _fvm.VirtualLineCount)
		{
			num = _buffer.GetLineEndOffset(_fvm.LastVisibleLine) - 1;
		}
		else
		{
			num = ((_nVisibleLineCount != 0 || !_bLastLinePartial) ? (GetScreenLineEndOffset(_nVisibleLineCount - _properties.ElectricBorders - 1) - 1) : (-1));
			if (num == -1)
			{
				num = _buffer.GetLineEndOffset(_fvm.LastVisibleLine) - 1;
			}
		}
		if (bSelect)
		{
			ExtendSelection(_nCaret, num);
		}
		else if (!_bMultiSelect)
		{
			SelectNone();
		}
		MoveCaretPosition(num);
	}

	public void GotoBufferStart(bool bSelect)
	{
		if (!HandleSelectionModeSwitchBackward(bSelect))
		{
			int lineStartOffset = _buffer.GetLineStartOffset(_fvm.FirstVisibleLine);
			if (bSelect)
			{
				ExtendSelection(_nCaret, lineStartOffset);
			}
			else if (!_bMultiSelect)
			{
				SelectNone();
			}
			MoveCaretPosition(lineStartOffset);
		}
	}

	public void GotoBufferEnd(bool bSelect)
	{
		if (!HandleSelectionModeSwitchForward(bSelect))
		{
			int num = _buffer.GetLineEndOffset(_fvm.LastVisibleLine) - 1;
			if (bSelect)
			{
				ExtendSelection(_nCaret, num);
			}
			else if (!_bMultiSelect)
			{
				SelectNone();
			}
			MoveCaretPosition(num);
		}
	}

	public void GotoMatchingBracket()
	{
		int num = _nCaret - _buffer.GetLineStartOffset(_nCaretLine);
		if (num >= 0)
		{
			num = ((num > 0) ? (num - 1) : 0);
			MyTextUtilities.FindMatchingBlocks(this, _nCaretLine, num, bCancelIfTooSlow: false, out var nBracketOffset, out var nBracketLength);
			SelectNone();
			if (nBracketOffset >= 0)
			{
				int nNewCaret = ((_nCaret > nBracketOffset) ? (nBracketOffset + nBracketLength) : nBracketOffset);
				MoveCaretPosition(nNewCaret);
			}
		}
	}

	private bool HandleSelectionModeSwitchBackward(bool bSelect)
	{
		if (!bSelect && _selection.Count != 0)
		{
			Selection selectionAtOffset = GetSelectionAtOffset(_nCaret);
			if (selectionAtOffset != null)
			{
				if (!_bMultiSelect)
				{
					SelectNone();
					CaretPosition = selectionAtOffset.Start;
					return true;
				}
				if (_nCaret != selectionAtOffset.Start)
				{
					MoveCaretPosition(selectionAtOffset.Start);
					return true;
				}
			}
		}
		return false;
	}

	private bool HandleSelectionModeSwitchForward(bool bSelect)
	{
		if (!bSelect && _selection.Count != 0)
		{
			Selection selectionAtOffset = GetSelectionAtOffset(_nCaret);
			if (selectionAtOffset != null)
			{
				if (!_bMultiSelect)
				{
					SelectNone();
					CaretPosition = selectionAtOffset.End;
					return true;
				}
				if (_nCaret != selectionAtOffset.End)
				{
					MoveCaretPosition(selectionAtOffset.End);
					return true;
				}
			}
		}
		return false;
	}

	private bool CaretAtLineEnd()
	{
		int lineEndOffset = _buffer.GetLineEndOffset(_nCaretLine);
		if (lineEndOffset - 1 < _nCaret)
		{
			return false;
		}
		return string.IsNullOrWhiteSpace(_buffer.GetText(_nCaret, lineEndOffset - _nCaret - 1));
	}

	public void UserInput(char ch)
	{
		if (!_buffer.Modifiable || _buffer.TokenMarker.BeforeUserInput(this, ch))
		{
			return;
		}
		if (ch == '\t')
		{
			if (_selection.Count == 1)
			{
				Selection selection = _selection[0];
				if (selection.StartLine == selection.EndLine && (selection.Start != _buffer.GetLineStartOffset(selection.StartLine) || selection.End != _buffer.GetLineEndOffset(selection.StartLine) - 1))
				{
					InsertTab();
				}
				else
				{
					ShiftIndentRight();
				}
			}
			else if (_selection.Count != 0)
			{
				ShiftIndentRight();
			}
			else
			{
				InsertTab();
			}
			return;
		}
		string text = null;
		bool flag = ch == '\r' || ch == '\n';
		if (flag)
		{
			if (_bSingleLine)
			{
				return;
			}
			if (CaretAtLineEnd())
			{
				text = AutoIndent(_nCaretLine);
			}
		}
		if (_selection.Count != 0)
		{
			if (!(_selection[0] is RectSelection))
			{
				SelectedText = ch.ToString();
				_buffer.TokenMarker.AfterUserInput(this, ch);
				return;
			}
			RectSelection rectSelection = (RectSelection)_selection[0];
			if (!rectSelection.EditStarted)
			{
				try
				{
					_buffer.BeginCompoundAction();
					MoveCaretPosition(rectSelection.Start);
					int virtualWidth = _buffer.GetVirtualWidth(rectSelection.StartLine, rectSelection.Start - _buffer.GetLineStartOffset(rectSelection.StartLine));
					virtualWidth += rectSelection.ExtraStartVirt;
					for (int i = rectSelection.StartLine; i <= rectSelection.EndLine; i++)
					{
						int start = rectSelection.GetStart(_buffer, i);
						int end = rectSelection.GetEnd(_buffer, i);
						_buffer.Remove(start, end - start);
						_buffer.InsertAtColumn(i, virtualWidth, ch.ToString());
					}
					MoveCaretPosition(rectSelection.Start + rectSelection.ExtraStartVirt + 1);
					int start2 = rectSelection.GetStart(_buffer, rectSelection.EndLine);
					RectSelection rectSelection2 = new RectSelection(rectSelection.Start + rectSelection.ExtraStartVirt, start2 + 1);
					rectSelection2.EditStarted = true;
					SetSelection(rectSelection2);
				}
				finally
				{
					_buffer.EndCompoundAction();
				}
				_buffer.TokenMarker.AfterUserInput(this, ch);
				return;
			}
		}
		if (ch == ' ')
		{
			if (DoWordWrap(bSpaceInserted: true))
			{
				_buffer.TokenMarker.AfterUserInput(this, ch);
				return;
			}
		}
		else
		{
			DoWordWrap(bSpaceInserted: false);
		}
		if (_selection.Count == 1 && _selection[0] is RectSelection)
		{
			try
			{
				_buffer.BeginCompoundAction();
				RectSelection rectSelection3 = (RectSelection)_selection[0];
				int startLine = rectSelection3.StartLine;
				_ = rectSelection3.Start;
				int virtualWidth2 = _buffer.GetVirtualWidth(CaretLine, CaretPosition - _buffer.GetLineStartOffset(CaretLine));
				virtualWidth2 = _buffer.GetVirtualWidth(startLine, CaretPosition - _buffer.GetLineStartOffset(startLine));
				for (int j = rectSelection3.StartLine; j <= rectSelection3.EndLine; j++)
				{
					_buffer.InsertAtColumn(j, virtualWidth2, ch.ToString());
				}
			}
			finally
			{
				_buffer.EndCompoundAction();
			}
			_buffer.TokenMarker.AfterUserInput(this, ch);
			return;
		}
		bool flag2 = _bOverwrite || flag;
		try
		{
			if (flag2)
			{
				_buffer.BeginCompoundAction();
			}
			if (_bOverwrite && _nCaret < _buffer.GetLineEndOffset(_nCaretLine) - 1)
			{
				_buffer.Remove(_nCaret, 1);
			}
			_buffer.Insert(_nCaret, ch.ToString());
			if (flag)
			{
				_buffer.IndentLine(_nCaretLine, bCanIncreaseIndent: true, bCanDecreaseIndent: true);
			}
			if (!string.IsNullOrEmpty(text))
			{
				int nCaret = _nCaret;
				_buffer.Insert(_nCaret, Environment.NewLine + text);
				MoveCaretPosition(nCaret);
			}
		}
		finally
		{
			if (flag2)
			{
				_buffer.EndCompoundAction();
			}
		}
		_buffer.TokenMarker.AfterUserInput(this, ch);
	}

	public void ToggleOverwrite()
	{
		Overwrite = !Overwrite;
	}

	public void Backspace()
	{
		if (!_buffer.Modifiable)
		{
			return;
		}
		if (_selection.Count != 0)
		{
			if (_selection[0] is RectSelection)
			{
				RectSelection rectSelection = (RectSelection)_selection[0];
				if (rectSelection.EditStarted)
				{
					if (_nCaret == 0)
					{
						return;
					}
					try
					{
						_buffer.BeginCompoundAction();
						if (CaretPosition == rectSelection.GetStart(_buffer, CaretLine))
						{
							return;
						}
						int virtualWidth = _buffer.GetVirtualWidth(CaretLine, CaretPosition - _buffer.GetLineStartOffset(CaretLine));
						for (int i = rectSelection.StartLine; i <= rectSelection.EndLine; i++)
						{
							int nTotalVirtualWidth = 0;
							int num = _buffer.GetLineStartOffset(i) + _buffer.FindOffsetByVirtualColumn(i, virtualWidth - 1, out nTotalVirtualWidth);
							if (num != -1)
							{
								_buffer.Remove(num, 1);
							}
						}
						return;
					}
					finally
					{
						_buffer.EndCompoundAction();
					}
				}
				try
				{
					_buffer.BeginCompoundAction();
					rectSelection.SetText(_buffer, null);
				}
				finally
				{
					_buffer.EndCompoundAction();
				}
				ResizeSelection(rectSelection.Start + rectSelection.ExtraStartVirt, rectSelection.GetEnd(_buffer, rectSelection.EndLine), 0, bRect: true);
				MoveCaretPosition(rectSelection.Start);
			}
			else
			{
				SelectedText = null;
			}
		}
		else if (_nCaret != 0)
		{
			_buffer.Remove(_nCaret - 1, 1);
		}
	}

	public void BackspaceWord()
	{
		if (!_buffer.Modifiable)
		{
			return;
		}
		if (_selection.Count != 0)
		{
			SelectedText = null;
			return;
		}
		int lineStartOffset = _buffer.GetLineStartOffset(_nCaretLine);
		int num = _nCaret - lineStartOffset;
		string lineText = _buffer.GetLineText(_nCaretLine);
		if (num == 0)
		{
			if (lineStartOffset == 0)
			{
				return;
			}
			num--;
		}
		else
		{
			num = TextUtilities.FindWordStart(lineText, num - 1, _buffer.TokenMarker.NoWordSep);
		}
		_buffer.Remove(num + lineStartOffset, _nCaret - num - lineStartOffset);
	}

	public void Delete()
	{
		if (!_buffer.Modifiable)
		{
			return;
		}
		if (_selection.Count != 0)
		{
			if (_selection[0] is RectSelection)
			{
				RectSelection rectSelection = (RectSelection)_selection[0];
				if (rectSelection.EditStarted)
				{
					if (_nCaret == _buffer.Length)
					{
						return;
					}
					try
					{
						_buffer.BeginCompoundAction();
						if (CaretPosition == rectSelection.GetEnd(_buffer, CaretLine))
						{
							return;
						}
						int virtualWidth = _buffer.GetVirtualWidth(CaretLine, CaretPosition - _buffer.GetLineStartOffset(CaretLine));
						for (int i = rectSelection.StartLine; i <= rectSelection.EndLine; i++)
						{
							int nTotalVirtualWidth = 0;
							int num = _buffer.GetLineStartOffset(i) + _buffer.FindOffsetByVirtualColumn(i, virtualWidth, out nTotalVirtualWidth);
							if (num != -1)
							{
								_buffer.Remove(num, 1);
							}
						}
						return;
					}
					finally
					{
						_buffer.EndCompoundAction();
					}
				}
				try
				{
					_buffer.BeginCompoundAction();
					rectSelection.SetText(_buffer, null);
				}
				finally
				{
					_buffer.EndCompoundAction();
				}
				ResizeSelection(rectSelection.Start + rectSelection.ExtraStartVirt, rectSelection.GetEnd(_buffer, rectSelection.EndLine), 0, bRect: true);
				MoveCaretPosition(rectSelection.Start);
			}
			else
			{
				SelectedText = null;
			}
		}
		else if (_nCaret != _buffer.Length)
		{
			_buffer.Remove(_nCaret, 1);
		}
	}

	public void DeleteToEndOfLine()
	{
		if (_buffer.Modifiable)
		{
			_buffer.Remove(_nCaret, _buffer.GetLineEndOffset(_nCaretLine) - _nCaret - 1);
		}
	}

	public void DeleteLine()
	{
		if (!_buffer.Modifiable)
		{
			return;
		}
		int num = _buffer.GetLineStartOffset(_nCaretLine);
		int num2 = _buffer.GetLineEndOffset(_nCaretLine);
		if (num2 > _buffer.Length)
		{
			if (num > 0)
			{
				num--;
			}
			num2--;
		}
		int num3 = ((Point)OffsetToXY(_nCaretLine, _nCaret - num)).X;
		try
		{
			_buffer.BeginCompoundAction();
			_buffer.Remove(num, num2 - num);
		}
		finally
		{
			_buffer.EndCompoundAction();
		}
		int num4 = _buffer.LineCount - 1;
		if (_nCaretLine == num4)
		{
			CaretPosition = _buffer.GetLineStartOffset(num4) + XToOffset(_nCaretLine, num3);
		}
		else
		{
			CaretPosition = num + XToOffset(_nCaretLine, num3);
		}
	}

	public void DeleteParagraph()
	{
		if (!_buffer.Modifiable)
		{
			return;
		}
		int num = 0;
		int num2 = _buffer.Length;
		for (int num3 = _nCaretLine - 1; num3 >= 0; num3--)
		{
			string lineText = _buffer.GetLineText(num3);
			bool flag = false;
			string text = lineText;
			foreach (char c in text)
			{
				if (c != '\t' && c != ' ')
				{
					flag = true;
				}
			}
			if (!flag)
			{
				num = _buffer.GetLineStartOffset(num3);
				break;
			}
		}
		for (int j = _nCaretLine + 1; j < _buffer.LineCount; j++)
		{
			string lineText2 = _buffer.GetLineText(j);
			bool flag2 = false;
			string text = lineText2;
			foreach (char c2 in text)
			{
				if (c2 != '\t' && c2 != ' ')
				{
					flag2 = true;
				}
			}
			if (!flag2)
			{
				num2 = _buffer.GetLineEndOffset(j) - 1;
				break;
			}
		}
		_buffer.Remove(num, num2 - num);
	}

	public void DeleteToStartOfLine()
	{
		if (_buffer.Modifiable)
		{
			int lineStartOffset = _buffer.GetLineStartOffset(_nCaretLine);
			_buffer.Remove(lineStartOffset, _nCaret - lineStartOffset);
		}
	}

	public void DeleteWord()
	{
		if (!_buffer.Modifiable)
		{
			return;
		}
		if (_selection.Count != 0)
		{
			SelectedText = null;
			return;
		}
		int lineStartOffset = _buffer.GetLineStartOffset(_nCaretLine);
		int num = _nCaret - lineStartOffset;
		string lineText = _buffer.GetLineText(_nCaretLine);
		if (num == lineText.Length)
		{
			if (lineStartOffset + num == _buffer.Length)
			{
				return;
			}
			num++;
		}
		else
		{
			num = TextUtilities.FindWordEnd(lineText, num + 1, _buffer.TokenMarker.NoWordSep);
		}
		_buffer.Remove(_nCaret, num + lineStartOffset - _nCaret);
	}

	public void ToggleMultiSelect()
	{
		MultiSelect = !MultiSelect;
	}

	public void GotoParentFold()
	{
		int foldLevel = _buffer.GetFoldLevel(_nCaretLine);
		int num = -1;
		for (int num2 = _nCaretLine - 1; num2 >= 0; num2--)
		{
			if (_buffer.GetFoldLevel(num2) < foldLevel)
			{
				num = num2;
				break;
			}
		}
		if (num != -1)
		{
			int nMagicCaret = _nMagicCaret;
			int nNewCaret = _buffer.GetLineStartOffset(num) + XToOffset(num, nMagicCaret + 1);
			if (!_bMultiSelect)
			{
				SelectNone();
			}
			MoveCaretPosition(nNewCaret);
			_nMagicCaret = nMagicCaret;
		}
	}

	public void GotoNextFold(bool bSelect)
	{
		if (HandleSelectionModeSwitchForward(bSelect))
		{
			return;
		}
		int num = -1;
		for (int i = _nCaretLine + 1; i < _buffer.LineCount; i++)
		{
			if (_buffer.IsFoldStart(i) && _fvm.IsLineVisible(i))
			{
				num = i;
				break;
			}
		}
		if (num != -1)
		{
			int nMagicCaret = _nMagicCaret;
			int num2 = _buffer.GetLineStartOffset(num) + XToOffset(num, nMagicCaret + 1);
			if (bSelect)
			{
				ExtendSelection(_nCaret, num2);
			}
			else if (!_bMultiSelect)
			{
				SelectNone();
			}
			MoveCaretPosition(num2);
			_nMagicCaret = nMagicCaret;
		}
	}

	public void GotoPrevFold(bool bSelect)
	{
		if (HandleSelectionModeSwitchBackward(bSelect))
		{
			return;
		}
		int num = -1;
		for (int num2 = _nCaretLine - 1; num2 >= 0; num2--)
		{
			if (_buffer.IsFoldStart(num2) && _fvm.IsLineVisible(num2))
			{
				num = num2;
				break;
			}
		}
		if (num != -1)
		{
			int nMagicCaret = _nMagicCaret;
			int num3 = _buffer.GetLineStartOffset(num) + XToOffset(num, nMagicCaret + 1);
			if (bSelect)
			{
				ExtendSelection(_nCaret, num3);
			}
			else if (!_bMultiSelect)
			{
				SelectNone();
			}
			MoveCaretPosition(num3);
			_nMagicCaret = nMagicCaret;
		}
	}

	public void CollapseFold()
	{
		int num = ((Point)OffsetToXY(_nCaretLine, _nCaret - _buffer.GetLineStartOffset(_nCaretLine))).X;
		_fvm.CollapseFold(_nCaretLine);
		if (!_fvm.IsLineVisible(_nCaretLine))
		{
			int prevVisibleLine = _fvm.GetPrevVisibleLine(_nCaretLine);
			if (!_bMultiSelect)
			{
				SelectNone();
			}
			MoveCaretPosition(_buffer.GetLineStartOffset(prevVisibleLine) + XToOffset(prevVisibleLine, num));
		}
	}

	public void ExpandFold(bool bFully)
	{
		int num = ((Point)OffsetToXY(_nCaretLine, _nCaret - _buffer.GetLineStartOffset(_nCaretLine))).X;
		int num2 = _fvm.ExpandFold(_nCaretLine, bFully);
		if (!bFully && num2 == -1)
		{
			if (!_bMultiSelect)
			{
				SelectNone();
			}
			MoveCaretPosition(_buffer.GetLineStartOffset(num2) + XToOffset(num2, num));
		}
	}

	public void ExpandFold(int startLine, int endLine)
	{
		_fvm.ExpandFold(startLine, endLine);
	}

	public void SelectFold()
	{
		SelectFold(_nCaretLine);
	}

	public void SelectFold(int nLine)
	{
		_buffer.GetFoldAtLine(nLine, out var nStartLine, out var nEndLine);
		int num = _buffer.GetLineEndOffset(nEndLine) - 1;
		Selection selection = new RangeSelection(_buffer.GetLineStartOffset(nStartLine), num);
		if (_bMultiSelect)
		{
			AddToSelection(selection);
		}
		else
		{
			SetSelection(selection);
		}
		MoveCaretPosition(num);
	}

	public void NarrowToFold()
	{
		_buffer.GetFoldAtLine(_nCaretLine, out var nStartLine, out var nEndLine);
		if (nStartLine != 0 || nEndLine != _buffer.LineCount - 1)
		{
			_fvm.Narrow(nStartLine, nEndLine);
		}
	}

	public void NarrowToSelection()
	{
		if (_selection.Count == 1)
		{
			Selection selection = _selection[0];
			_fvm.Narrow(selection.StartLine, selection.EndLine);
			SelectNone();
		}
	}

	public void SpacesToTabs()
	{
		if (!_buffer.Modifiable)
		{
			return;
		}
		try
		{
			_buffer.BeginCompoundAction();
			int tabSize = _properties.TabSize;
			if (_selection.Count == 0)
			{
				Text = TextUtilities.SpacesToTabs(Text, tabSize);
				return;
			}
			Selection[] array = _selection.ToArray();
			foreach (Selection selection in array)
			{
				SetSelectedText(selection, TextUtilities.SpacesToTabs(GetSelectedText(selection), tabSize));
			}
		}
		finally
		{
			_buffer.EndCompoundAction();
		}
	}

	public void TabsToSpaces()
	{
		if (!_buffer.Modifiable)
		{
			return;
		}
		try
		{
			_buffer.BeginCompoundAction();
			int tabSize = _properties.TabSize;
			if (_selection.Count == 0)
			{
				Text = TextUtilities.TabsToSpaces(Text, tabSize);
				return;
			}
			Selection[] array = _selection.ToArray();
			foreach (Selection selection in array)
			{
				SetSelectedText(selection, TextUtilities.TabsToSpaces(GetSelectedText(selection), tabSize));
			}
		}
		finally
		{
			_buffer.EndCompoundAction();
		}
	}

	public void ToUpperCase()
	{
		if (!_buffer.Modifiable)
		{
			return;
		}
		try
		{
			_buffer.BeginCompoundAction();
			RememberSelection(out var s, out var nCaretPosition);
			for (int i = 0; i < s.Length; i++)
			{
				SetSelectedText(s[i], GetSelectedText(s[i]).ToUpper());
			}
			RestoreSelection(s, nCaretPosition);
		}
		finally
		{
			_buffer.EndCompoundAction();
		}
	}

	public void ToLowerCase()
	{
		if (!_buffer.Modifiable)
		{
			return;
		}
		try
		{
			_buffer.BeginCompoundAction();
			RememberSelection(out var s, out var nCaretPosition);
			for (int i = 0; i < s.Length; i++)
			{
				SetSelectedText(s[i], GetSelectedText(s[i]).ToLower());
			}
			RestoreSelection(s, nCaretPosition);
		}
		finally
		{
			_buffer.EndCompoundAction();
		}
	}

	private void RememberSelection(out Selection[] s, out int nCaretPosition)
	{
		s = new Selection[_selection.Count];
		nCaretPosition = CaretPosition;
		for (int i = 0; i < _selection.Count; i++)
		{
			s[i] = (Selection)_selection[i].Clone();
		}
	}

	private void RestoreSelection(Selection[] s, int nCaretPosition)
	{
		AddToSelection(s);
		MoveCaretPosition(nCaretPosition);
	}

	public void RemoveTrailingWhitespace()
	{
		if (_buffer.Modifiable)
		{
			_buffer.RemoveTrailingWhitespace(SelectedLines);
		}
	}

	public void InsertEnterAndIndent()
	{
		if (_buffer.Modifiable)
		{
			try
			{
				_buffer.BeginCompoundAction();
				SelectedText = "\n";
				_buffer.IndentLine(_nCaretLine, bCanIncreaseIndent: true, bCanDecreaseIndent: false);
			}
			finally
			{
				_buffer.EndCompoundAction();
			}
		}
	}

	public void InsertTabAndIndent()
	{
		if (!_buffer.Modifiable)
		{
			return;
		}
		if (_selection.Count == 0)
		{
			string lineText = _buffer.GetLineText(_nCaretLine);
			int lineStartOffset = _buffer.GetLineStartOffset(_nCaretLine);
			int leadingWhitespace = TextUtilities.GetLeadingWhitespace(lineText);
			if (_nCaret - lineStartOffset <= leadingWhitespace && _buffer.IndentLine(_nCaretLine, bCanIncreaseIndent: true, bCanDecreaseIndent: false))
			{
				return;
			}
		}
		UserInput('\t');
	}

	public void IndentSelectedLines()
	{
		if (_buffer.Modifiable)
		{
			_buffer.IndentLines(SelectedLines);
			SelectNone();
		}
	}

	public void ShiftIndentLeft()
	{
		if (!_buffer.Modifiable)
		{
			return;
		}
		if (_selection.Count == 1 && _selection[0] is RectSelection)
		{
			RectSelection selection = null;
			try
			{
				_buffer.BeginCompoundAction();
				int startLine = ((RectSelection)_selection[0]).StartLine;
				int start = ((RectSelection)_selection[0]).Start;
				int endLine = ((RectSelection)_selection[0]).EndLine;
				int end = ((RectSelection)_selection[0]).End;
				int virtualWidth = _buffer.GetVirtualWidth(startLine, start - _buffer.GetLineStartOffset(startLine));
				string text = TextUtilities.CreateWhitespace(_properties.TabSize, (!_properties.NoTabs) ? _properties.TabSize : 0);
				bool flag = true;
				for (int i = startLine; i <= endLine; i++)
				{
					int nTotalVirtualWidth;
					int num = _buffer.FindOffsetByVirtualColumn(i, virtualWidth, out nTotalVirtualWidth);
					if (num < 0)
					{
						flag = false;
						break;
					}
					if (!_buffer.GetLineText(i).Substring(0, num).EndsWith(text))
					{
						flag = false;
						break;
					}
				}
				if (flag)
				{
					for (int j = startLine; j <= endLine; j++)
					{
						int nTotalVirtualWidth2;
						int num2 = _buffer.GetLineStartOffset(j) + _buffer.FindOffsetByVirtualColumn(j, virtualWidth, out nTotalVirtualWidth2);
						_buffer.Remove(num2 - text.Length, text.Length);
					}
				}
				selection = new RectSelection(startLine, start - text.Length, endLine, end - text.Length * (endLine - startLine + 1));
			}
			finally
			{
				_buffer.EndCompoundAction();
			}
			if (Selection != null)
			{
				SetSelection(selection);
			}
		}
		else
		{
			_buffer.ShiftIndentLeft(SelectedLines);
		}
	}

	public void ShiftIndentRight()
	{
		if (!_buffer.Modifiable)
		{
			return;
		}
		if (_selection.Count == 1 && _selection[0] is RectSelection)
		{
			RectSelection selection = null;
			try
			{
				_buffer.BeginCompoundAction();
				int startLine = ((RectSelection)_selection[0]).StartLine;
				int start = ((RectSelection)_selection[0]).Start;
				int endLine = ((RectSelection)_selection[0]).EndLine;
				int end = ((RectSelection)_selection[0]).End;
				int virtualWidth = _buffer.GetVirtualWidth(startLine, start - _buffer.GetLineStartOffset(startLine));
				string text = TextUtilities.CreateWhitespace(_properties.TabSize, (!_properties.NoTabs) ? _properties.TabSize : 0);
				for (int i = startLine; i <= endLine; i++)
				{
					_buffer.InsertAtColumn(i, virtualWidth, text);
				}
				selection = new RectSelection(startLine, start + text.Length, endLine, end + text.Length * (endLine - startLine + 1));
			}
			finally
			{
				_buffer.EndCompoundAction();
			}
			if (Selection != null)
			{
				SetSelection(selection);
			}
		}
		else
		{
			_buffer.ShiftIndentRight(SelectedLines);
		}
	}

	public void JoinLines()
	{
		int lineEndOffset = _buffer.GetLineEndOffset(_nCaretLine);
		if (lineEndOffset <= _buffer.Length)
		{
			_buffer.Remove(lineEndOffset - 1, TextUtilities.GetLeadingWhitespace(_buffer.GetLineText(_nCaretLine + 1)) + 1);
			CaretPosition = lineEndOffset - 1;
		}
	}

	public Token GetToken(int nPosition)
	{
		try
		{
			int num = Buffer.FindLineByOffset(nPosition);
			return GetToken(num, nPosition - Buffer.GetLineStartOffset(num));
		}
		catch
		{
			return null;
		}
	}

	public Token GetToken(int nPhysicalLine, int nOffset)
	{
		for (Token token = _chunkCache.LineToChunkList(nPhysicalLine); token != null; token = token.Next)
		{
			if (token.Offset <= nOffset && nOffset < token.Offset + token.Length)
			{
				return token;
			}
		}
		return null;
	}

	public Token GetTokenWithReleaseLock(int nPhysicalLine, int nOffset)
	{
		for (Token token = _chunkCache.LineToChunkListWithReleaseLock(nPhysicalLine); token != null; token = token.Next)
		{
			if (token.Offset <= nOffset && nOffset < token.Offset + token.Length)
			{
				return token;
			}
		}
		return null;
	}

	public void InvalidateTokens()
	{
		_chunkCache.InvalidateAll();
	}

	protected virtual void OnVisiblePartChanged(EventArgs e)
	{
		if (_ehVisiblePartChanged != null)
		{
			_ehVisiblePartChanged.Invoke(this, e);
		}
	}

	private string AutoIndent(int nLine)
	{
		return _buffer.TokenMarker.AutoIndent(this, nLine);
	}

	internal void HandleKeyDown(KeyEventArgs e)
	{
		bool flag = true;
		bool flag2 = true;
		e.Handled = true;
		switch (e.KeyData)
		{
		case Keys.Space | Keys.Control:
			Buffer.TokenMarker.OpenIntellisenseOnUserInput(this);
			_bSuppressNextKeyEvent = true;
			break;
		case Keys.Space | Keys.Shift | Keys.Control:
			Buffer.TokenMarker.QueryStartQuickTip(this, CaretPosition);
			break;
		case Keys.Up | Keys.Control:
			ScrollUpLine();
			break;
		case Keys.Prior | Keys.Control:
			ScrollUpPage();
			break;
		case Keys.Down | Keys.Control:
			ScrollDownLine();
			break;
		case Keys.Next | Keys.Control:
			ScrollDownPage();
			break;
		case Keys.Right:
			GotoNextCharacter(bSelect: false, bRect: false);
			break;
		case Keys.Right | Keys.Shift:
			GotoNextCharacter(bSelect: true, bRect: false);
			break;
		case Keys.Right | Keys.Shift | Keys.Alt:
			GotoNextCharacter(bSelect: true, bRect: true);
			break;
		case Keys.Down:
			GotoNextLine(bSelect: false);
			break;
		case Keys.Down | Keys.Shift:
			GotoNextLine(bSelect: true);
			break;
		case Keys.Down | Keys.Shift | Keys.Alt:
			GotoNextLine(bSelect: true, bRect: true);
			break;
		case Keys.Next:
			GotoNextPage(bSelect: false);
			break;
		case Keys.Next | Keys.Shift:
			GotoNextPage(bSelect: true);
			break;
		case Keys.Right | Keys.Control:
			GotoNextWord(bSelect: false);
			break;
		case Keys.Right | Keys.Shift | Keys.Control:
			GotoNextWord(bSelect: true);
			break;
		case Keys.Left:
			GotoPrevCharacter(bSelect: false, bRect: false);
			break;
		case Keys.Left | Keys.Shift:
			GotoPrevCharacter(bSelect: true, bRect: false);
			break;
		case Keys.Left | Keys.Shift | Keys.Alt:
			GotoPrevCharacter(bSelect: true, bRect: true);
			break;
		case Keys.Up:
			GotoPrevLine(bSelect: false, bRect: false);
			break;
		case Keys.Up | Keys.Shift:
			GotoPrevLine(bSelect: true, bRect: false);
			break;
		case Keys.Up | Keys.Shift | Keys.Alt:
			GotoPrevLine(bSelect: true, bRect: true);
			break;
		case Keys.Prior:
			GotoPrevPage(bSelect: false);
			break;
		case Keys.Prior | Keys.Shift:
			GotoPrevPage(bSelect: true);
			break;
		case Keys.Left | Keys.Control:
			GotoPrevWord(bSelect: false);
			break;
		case Keys.Left | Keys.Shift | Keys.Control:
			GotoPrevWord(bSelect: true);
			break;
		case Keys.Home:
			_nSubsequentHome++;
			flag = false;
			SmartHome(bSelect: false);
			break;
		case Keys.Home | Keys.Shift:
			_nSubsequentHome++;
			flag = false;
			SmartHome(bSelect: true);
			break;
		case Keys.End:
			_nSubsequentEnd++;
			flag2 = false;
			SmartEnd(bSelect: false);
			break;
		case Keys.End | Keys.Shift:
			_nSubsequentEnd++;
			flag2 = false;
			SmartEnd(bSelect: true);
			break;
		case Keys.Home | Keys.Control:
			GotoBufferStart(bSelect: false);
			break;
		case Keys.Home | Keys.Shift | Keys.Control:
			GotoBufferStart(bSelect: true);
			break;
		case Keys.End | Keys.Control:
			GotoBufferEnd(bSelect: false);
			break;
		case Keys.End | Keys.Shift | Keys.Control:
			GotoBufferEnd(bSelect: true);
			break;
		case Keys.Insert:
			ToggleOverwrite();
			break;
		case Keys.Back:
		case Keys.Back | Keys.Shift:
			Backspace();
			break;
		case Keys.Back | Keys.Control:
			BackspaceWord();
			break;
		case Keys.Back | Keys.Shift | Keys.Control:
			DeleteToStartOfLine();
			break;
		case Keys.Delete:
			Delete();
			break;
		case Keys.Delete | Keys.Control:
			DeleteWord();
			break;
		case Keys.Delete | Keys.Shift | Keys.Control:
			DeleteToEndOfLine();
			break;
		case Keys.Left | Keys.Alt:
			ShiftIndentLeft();
			break;
		case Keys.Right | Keys.Alt:
			ShiftIndentRight();
			break;
		case Keys.Tab:
			UserInput('\t');
			break;
		case Keys.Tab | Keys.Shift:
			ShiftIndentLeft();
			break;
		case Keys.Escape:
		{
			Buffer.TokenMarker.BeforeUserInput(this, '\u001b');
			Selection selectionAtOffset = GetSelectionAtOffset(CaretPosition);
			if (selectionAtOffset != null && selectionAtOffset is RectSelection)
			{
				SelectNone();
			}
			CloseQuickTip();
			break;
		}
		case Keys.Z | Keys.Control:
		case Keys.Back | Keys.Alt:
			Undo();
			break;
		case Keys.Insert | Keys.Control:
		case Keys.C | Keys.Control:
			Copy();
			break;
		case Keys.Insert | Keys.Shift:
		case Keys.V | Keys.Control:
			Paste();
			break;
		case Keys.Delete | Keys.Shift:
		case Keys.X | Keys.Control:
			Cut();
			break;
		case Keys.Y | Keys.Control:
			Redo();
			break;
		default:
			e.Handled = false;
			break;
		}
		if (flag)
		{
			_nSubsequentHome = 0;
		}
		if (flag2)
		{
			_nSubsequentEnd = 0;
		}
		Buffer.TokenMarker.AfterKeyDown(this, e);
	}

	internal void HandleKeyPress(KeyPressEventArgs e)
	{
		e.Handled = true;
		if (e.KeyChar == '\n' && _bControlReturnForNewline)
		{
			UserInput('\n');
			return;
		}
		if (e.KeyChar == '\r')
		{
			Selection selectionAtOffset = GetSelectionAtOffset(CaretPosition);
			if (selectionAtOffset != null && selectionAtOffset is RectSelection)
			{
				SelectNone();
			}
			else
			{
				UserInput('\n');
			}
			return;
		}
		if (!char.IsControl(e.KeyChar))
		{
			if (!_bSuppressNextKeyEvent)
			{
				if (object.Equals(e.KeyChar, ' ') && _intellisense != null && _intellisense.Visible && _intellisense.Close(" "))
				{
					return;
				}
				UserInput(e.KeyChar);
			}
			else
			{
				e.Handled = false;
			}
		}
		_bSuppressNextKeyEvent = false;
	}

	internal void HandleWndProc(ref Message m)
	{
		switch (m.Msg)
		{
		case 772:
			if (CanUndo)
			{
				Undo();
			}
			m.Result = IntPtr.Zero;
			break;
		case 768:
			if (CanCut)
			{
				Cut();
			}
			m.Result = IntPtr.Zero;
			break;
		case 769:
			if (CanCopy)
			{
				Copy();
			}
			m.Result = IntPtr.Zero;
			break;
		case 770:
			if (CanPaste)
			{
				Paste();
			}
			m.Result = IntPtr.Zero;
			break;
		case 771:
			if (CanDelete)
			{
				Delete();
			}
			m.Result = IntPtr.Zero;
			break;
		}
	}

	internal void FoldStructureChanged()
	{
		_chunkCache.InvalidateAll();
		_nFirstPhysicalLine = _fvm.VirtualToPhysical(Math.Min(_fvm.VirtualLineCount - 1, _nFirstLine));
		FirstLine = _fvm.PhysicalToVirtual(_nFirstPhysicalLine);
		UpdateScrollBars();
		UpdateQuickTip(query: false);
		RecalculateLastPhysicalLine();
		_margin.Repaint();
		_textArea.Repaint();
	}

	internal void UpdateMaxHorizontalScrollWidth()
	{
		int maxHorizontalScrollWidth = _chunkCache.MaxHorizontalScrollWidth;
		if (maxHorizontalScrollWidth != _nMaxHorizontalScrollWidth)
		{
			_nMaxHorizontalScrollWidth = maxHorizontalScrollWidth;
			SetHorzScrollBarValues(Math.Max(0, Math.Min(_nMaxHorizontalScrollWidth + _nCharWidth - _textArea.Width, -_nHorizontalOffset)), _textArea.Width, 0, _nMaxHorizontalScrollWidth + _nCharWidth);
		}
		UpdateZoomBottonsBounds();
	}

	internal void RecalculateVisibleLines()
	{
		int num = _textArea.Height;
		int lineHeight = _textArea.LineHeight;
		_nVisibleLineCount = num / lineHeight;
		_bLastLinePartial = num % lineHeight != 0;
		_chunkCache.RecalculateVisibleLines();
		if (_bIsHandleExisting)
		{
			PropertiesChanged();
		}
	}

	private int FindSubregionByOffset(int nOffset, LineInfo[] lineInfo)
	{
		for (int i = 0; i < lineInfo.Length; i++)
		{
			if (nOffset >= lineInfo[i].Offset && nOffset < lineInfo[i].Offset + lineInfo[i].Length)
			{
				return i;
			}
		}
		return -1;
	}

	private int XToSubregionOffset(LineInfo lineInfo, int x, bool bRound)
	{
		int num = Chunk.XToOffset(lineInfo.Chunks, x - _nHorizontalOffset, bRound);
		if (num == -1 || num == lineInfo.Offset + lineInfo.Length)
		{
			num = lineInfo.Offset + lineInfo.Length - 1;
		}
		return num;
	}

	private int SubregionOffsetToX(LineInfo lineInfo, int nOffset)
	{
		return _nHorizontalOffset + Chunk.OffsetToX(lineInfo.Chunks, nOffset);
	}

	private int GetSubregionStartOffset(int nLine, int nSubregion)
	{
		LineInfo[] lineInfosForPhysicalLine = _chunkCache.GetLineInfosForPhysicalLine(nLine);
		return _buffer.GetLineStartOffset(lineInfosForPhysicalLine[nSubregion].PhysicalLine) + lineInfosForPhysicalLine[nSubregion].Offset;
	}

	private void _AddToSelection(Selection addMe)
	{
		if (addMe.Start > addMe.End)
		{
			throw new ArgumentOutOfRangeException("addMe.Start, addMe.End");
		}
		if (addMe.Start == addMe.End && (addMe is RangeSelection || (addMe is RectSelection && ((RectSelection)addMe).ExtraEndVirt == 0)))
		{
			return;
		}
		if (addMe.End > _buffer.Length)
		{
			addMe.End = _buffer.Length;
		}
		for (int i = 0; i < _selection.Count; i++)
		{
			Selection selection = _selection[i];
			if (selection.Overlaps(addMe))
			{
				addMe.Start = Math.Min(selection.Start, addMe.Start);
				addMe.End = Math.Max(selection.End, addMe.End);
				_selection.RemoveAt(i);
				i--;
			}
		}
		addMe.StartLine = _buffer.FindLineByOffset(addMe.Start);
		addMe.EndLine = _buffer.FindLineByOffset(addMe.End);
		bool flag = false;
		for (int j = 0; j < _selection.Count; j++)
		{
			Selection selection2 = _selection[j];
			if (addMe.Start < selection2.Start)
			{
				_selection.Insert(j, addMe);
				flag = true;
				break;
			}
		}
		if (!flag && addMe.Start <= addMe.End)
		{
			_selection.Add(addMe);
		}
		InvalidateLineRange(addMe.StartLine, addMe.EndLine);
	}

	private void FinishCaretUpdate(bool bDoElectricScroll, bool bFireCaretEvent, bool isSingleDrag = false)
	{
		if (!_bQueuedScrollTo)
		{
			_bQueuedScrollToElectric |= bDoElectricScroll;
			_bQueuedFireCaretEvent |= bFireCaretEvent;
			QueuedJob queuedJob = ((!isSingleDrag) ? new QueuedJob(QueuedJobMethod) : new QueuedJob(QueuedJobMethodWhenSingleDrag));
			if (_buffer.TransactionInProgress)
			{
				_bQueuedScrollTo = true;
				_queuedJobs.Add(queuedJob);
			}
			else
			{
				queuedJob();
			}
		}
	}

	private void QueuedJobMethod()
	{
		_bBlink = true;
		if (_bIsHandleExisting)
		{
			_caretTimer.Stop();
			_caretTimer.Start();
			ScrollToCaret(_bQueuedScrollToElectric);
			UpdateBlockHighlight();
		}
		if (_bQueuedFireCaretEvent)
		{
			FireCaretEvent();
		}
		_bQueuedScrollTo = false;
		_bQueuedScrollToElectric = false;
		_bQueuedFireCaretEvent = false;
		UpdateQuickTip(query: true);
	}

	private void QueuedJobMethodWhenSingleDrag()
	{
		_bBlink = true;
		if (_bIsHandleExisting)
		{
			_caretTimer.Stop();
			_caretTimer.Start();
			ScrollToCaret(_bQueuedScrollToElectric);
			UpdateBlockHighlight(isSingleDrag: true);
		}
		if (_bQueuedFireCaretEvent)
		{
			FireCaretEvent();
		}
		_bQueuedScrollTo = false;
		_bQueuedScrollToElectric = false;
		_bQueuedFireCaretEvent = false;
		UpdateQuickTip(query: true);
	}

	private void FireCaretEvent()
	{
		if (_ehCaretUpdate != null)
		{
			_ehCaretUpdate.Invoke(this, EventArgs.Empty);
		}
	}

	private void FireScrollEvent(bool bVertical)
	{
		if (bVertical)
		{
			if (_ehScrollVertically != null)
			{
				_ehScrollVertically.Invoke(this, EventArgs.Empty);
			}
		}
		else if (_ehScrollHorizontally != null)
		{
			_ehScrollHorizontally.Invoke(this, EventArgs.Empty);
		}
	}

	private void InsertTab()
	{
		if (_properties.NoTabs)
		{
			int lineStartOffset = _buffer.GetLineStartOffset(_nCaretLine);
			int tabSize = _properties.TabSize;
			string text = _buffer.GetText(lineStartOffset, _nCaret - lineStartOffset);
			int num = 0;
			for (int i = 0; i < text.Length; i++)
			{
				if (text[i] == '\t' || ++num >= tabSize)
				{
					num = 0;
				}
			}
			SelectedText = TextUtilities.CreateWhitespace(tabSize - num, 0);
		}
		else
		{
			SelectedText = "\t";
		}
	}

	private bool DoWordWrap(bool bSpaceInserted)
	{
		if (_properties.Wrap != Wrap.Hard || _properties.MaxLineLength <= 0)
		{
			return false;
		}
		string lineText = _buffer.GetLineText(_nCaretLine);
		int lineStartOffset = _buffer.GetLineStartOffset(_nCaretLine);
		int num = _buffer.GetLineEndOffset(_nCaretLine) - lineStartOffset - 1;
		int num2 = _nCaret - lineStartOffset;
		for (int i = num2; i < num; i++)
		{
			if (lineText[i] != ' ' && lineText[i] != '\t')
			{
				return false;
			}
		}
		bool result = false;
		int tabSize = _properties.TabSize;
		int maxLineLength = _properties.MaxLineLength;
		string wordBreakChars = _buffer.TokenMarker.WordBreakChars;
		int num3 = 0;
		int num4 = -1;
		bool flag = true;
		int num5 = 0;
		while (num5 < num2)
		{
			char c = lineText[num5];
			switch (c)
			{
			case '\t':
				num3 += tabSize - num3 % tabSize;
				if (!flag && num3 <= maxLineLength)
				{
					num4 = num5;
					flag = true;
				}
				break;
			case ' ':
				num3++;
				if (!flag && num3 <= maxLineLength)
				{
					num4 = num5;
					flag = true;
				}
				break;
			default:
				if (wordBreakChars != null && wordBreakChars.IndexOf(c) >= 0)
				{
					num3++;
					if (!flag && num3 <= maxLineLength)
					{
						num4 = num5;
						flag = true;
					}
				}
				else
				{
					num3++;
					flag = false;
				}
				break;
			}
			int num6;
			if (bSpaceInserted && num3 == maxLineLength && num5 == _nCaret - 1)
			{
				num6 = _nCaret;
				result = true;
			}
			else
			{
				if (num3 < maxLineLength || num4 == -1)
				{
					num5++;
					continue;
				}
				num6 = num4;
			}
			try
			{
				_buffer.BeginCompoundAction();
				_buffer.Insert(lineStartOffset + num6, "\n");
				_buffer.IndentLine(_nCaretLine, bCanIncreaseIndent: true, bCanDecreaseIndent: true);
				return result;
			}
			finally
			{
				_buffer.EndCompoundAction();
			}
		}
		return false;
	}

	private void UpdateBlockHighlight(bool isSingleDrag = false)
	{
		if (!_properties.BlockHighlight && !_properties.MarginBlockHighlight)
		{
			return;
		}
		if (_blockStartLine != -1 && _blockEndLine != -1)
		{
			InvalidateLineRange(_blockStartLine, _blockEndLine);
		}
		int num = _nCaret - _buffer.GetLineStartOffset(_nCaretLine);
		if (num >= 0)
		{
			MyTextUtilities.FindMatchingBlocks(this, _nCaretLine, num, bCancelIfTooSlow: true, out var blockStartOffset, out var blockStartLength, out var blockEndOffset, out var blockEndength, isSingleDrag);
			if (blockStartOffset != -1 && blockEndOffset != -1)
			{
				_blockStartLine = _buffer.FindLineByOffset(blockStartOffset);
				_blockStartPosition = blockStartOffset - _buffer.GetLineStartOffset(_blockStartLine);
				_blockStartLength = blockStartLength;
				_blockEndLine = _buffer.FindLineByOffset(blockEndOffset);
				_blockEndPosition = blockEndOffset - _buffer.GetLineStartOffset(_blockEndLine);
				_blockEndLength = blockEndength;
				InvalidateLineRange(_blockStartLine, _blockEndLine);
				return;
			}
		}
		_blockStartLine = -1;
		_blockStartPosition = -1;
		_blockStartLength = -1;
		_blockEndLine = -1;
		_blockEndPosition = -1;
		_blockEndLength = -1;
	}

	internal void RecalculateLastPhysicalLine()
	{
		if (!_bIsHandleExisting)
		{
			return;
		}
		int nLastPhysicalLine = _nLastPhysicalLine;
		if (_properties.Wrap == Wrap.Soft)
		{
			_chunkCache.UpdateChunksUpTo(_nVisibleLineCount);
			if (_chunkCache.LineInfo == null)
			{
				return;
			}
			for (int num = _nVisibleLineCount; num >= 0; num--)
			{
				LineInfo lineInfo = _chunkCache.LineInfo[num];
				if (lineInfo.PhysicalLine != -1)
				{
					_nLastPhysicalLine = lineInfo.PhysicalLine;
					_nLastScreenLine = num;
					break;
				}
			}
		}
		else
		{
			int num2 = Math.Min(_fvm.VirtualLineCount - 1, _nFirstLine + _nVisibleLineCount);
			_nLastPhysicalLine = _fvm.VirtualToPhysical(num2);
			_nLastScreenLine = num2 - _nFirstLine;
		}
		if (nLastPhysicalLine != _nLastPhysicalLine)
		{
			OnVisiblePartChanged(EventArgs.Empty);
		}
	}

	internal void NotifyFoldLevelChanged(int nStart, int nEnd)
	{
		if (!_bBufferChanging && nEnd != 0)
		{
			InvalidateLineRange(nStart - 1, nEnd - 1);
		}
		if (_ehFoldLevelChanged != null)
		{
			FoldLevelChangedEventArgs foldLevelChangedEventArgs = new FoldLevelChangedEventArgs(nStart, nEnd);
			_ehFoldLevelChanged.Invoke(this, foldLevelChangedEventArgs);
		}
	}

	internal void NotifyContentInserted(int nStartLine, int nStart, int nLineCount, int nLength)
	{
		if (_holdPosition != null)
		{
			_holdPosition.ContentInserted(nStart, nLength);
		}
		_chunkCache.InvalidateChunksFromPhysicalLine(nStartLine);
		_RecalculateLastPhysicalLine(nLineCount);
		RepaintAndScroll(nStartLine, nLineCount);
		foreach (Selection item in _selection)
		{
			bool flag = false;
			if ((item is RectSelection && item.Start > nStart) || (item is RangeSelection && item.Start >= nStart))
			{
				flag = true;
				item.Start += nLength;
				if (nLineCount != 0)
				{
					item.StartLine = _buffer.FindLineByOffset(item.Start);
				}
			}
			if (item.End >= nStart)
			{
				flag = true;
				item.End += nLength;
				if (nLineCount != 0)
				{
					item.EndLine = _buffer.FindLineByOffset(item.End);
				}
			}
			if (flag)
			{
				_nDelayedRepaintStart = Math.Min(_nDelayedRepaintStart, item.StartLine);
				_nDelayedRepaintEnd = Math.Max(_nDelayedRepaintEnd, item.EndLine);
			}
		}
		if (!_buffer.TransactionInProgress)
		{
			TransactionComplete();
		}
		if (_nRecentlyChangedLine < 0)
		{
			_nRecentlyChangedLine = nStartLine;
		}
		bool flag2 = ((_nCaret < nStart) ? MoveCaretPositionDelayNotifyLineChangeCommitted(_nCaret, bDoElectricScroll: true) : MoveCaretPositionDelayNotifyLineChangeCommitted(_nCaret + nLength, bDoElectricScroll: true));
		if (_ehContentInserted != null)
		{
			ContentChangedEventArgs contentChangedEventArgs = new ContentChangedEventArgs(nStartLine, nLineCount, nStart, nLength);
			_ehContentInserted.Invoke(this, contentChangedEventArgs);
		}
		if (flag2)
		{
			NotifyLineChangeCommitted(nLineCount);
		}
	}

	internal void NotifyContentRemoved(int nStartLine, int nStart, int nLineCount, int nLength)
	{
		if (_holdPosition != null)
		{
			_holdPosition.ContentRemoved(nStart, nLength);
		}
		_chunkCache.InvalidateChunksFromPhysicalLine(nStartLine);
		RepaintAndScroll(nStartLine, -nLineCount);
		_RecalculateLastPhysicalLine(-nLineCount);
		int num = nStart + nLength;
		for (int i = 0; i < _selection.Count; i++)
		{
			Selection selection = _selection[i];
			bool flag = false;
			if (selection.Start > nStart && selection.Start <= num)
			{
				selection.Start = nStart;
				flag = true;
			}
			else if (selection.Start > num)
			{
				selection.Start -= nLength;
				flag = true;
			}
			if (selection.End > nStart && selection.End <= num)
			{
				selection.End = nStart;
				flag = true;
			}
			else if (selection.End > num)
			{
				selection.End -= nLength;
				flag = true;
			}
			if (selection.Start == selection.End)
			{
				_selection.Remove(selection);
				i--;
				_nDelayedRepaintStart = Math.Min(_nDelayedRepaintStart, selection.StartLine);
				_nDelayedRepaintEnd = Math.Max(_nDelayedRepaintEnd, selection.EndLine);
			}
			else if (flag)
			{
				if (nLineCount != 0)
				{
					selection.StartLine = _buffer.FindLineByOffset(selection.Start);
					selection.EndLine = _buffer.FindLineByOffset(selection.End);
				}
				_nDelayedRepaintStart = Math.Min(_nDelayedRepaintStart, selection.StartLine);
				_nDelayedRepaintEnd = Math.Max(_nDelayedRepaintEnd, selection.EndLine);
			}
		}
		if (_nRecentlyChangedLine < 0)
		{
			_nRecentlyChangedLine = nStartLine;
		}
		int firstLine = FirstLine;
		bool flag2 = ((_nCaret > nStart && _nCaret <= num) ? MoveCaretPositionDelayNotifyLineChangeCommitted(nStart, bDoElectricScroll: false) : ((_nCaret <= num) ? MoveCaretPositionDelayNotifyLineChangeCommitted(_nCaret, bDoElectricScroll: true) : MoveCaretPositionDelayNotifyLineChangeCommitted(_nCaret - nLength, bDoElectricScroll: false)));
		if (FirstLine != firstLine)
		{
			_holdPosition = null;
		}
		if (!_buffer.TransactionInProgress)
		{
			TransactionComplete();
		}
		if (_ehContentRemoved != null)
		{
			ContentChangedEventArgs contentChangedEventArgs = new ContentChangedEventArgs(nStartLine, nLineCount, nStart, nLength);
			_ehContentRemoved.Invoke(this, contentChangedEventArgs);
		}
		if (flag2)
		{
			NotifyLineChangeCommitted();
		}
	}

	internal bool NotifyContentModifying()
	{
		if (_ehContentModifying != null)
		{
			CancelEventArgs cancelEventArgs = new CancelEventArgs();
			_ehContentModifying.Invoke(this, cancelEventArgs);
			return !cancelEventArgs.Cancel;
		}
		return true;
	}

	internal void NotifyDirtyChanged()
	{
		if (_ehDirtyChanged != null)
		{
			_ehDirtyChanged.Invoke(this, EventArgs.Empty);
		}
	}

	internal void NotifyLineChangeCommitted(int nLineCount = 1)
	{
		if (_buffer.TransactionInProgress)
		{
			_bDelayedNotifyLineChangedCommitted = true;
			return;
		}
		int nRecentlyChangedLine = _nRecentlyChangedLine;
		_nRecentlyChangedLine = -1;
		if (_ehLineChangeCommitted != null)
		{
			if (nLineCount > 1)
			{
				ContentInsertedEventArgs contentInsertedEventArgs = new ContentInsertedEventArgs(nRecentlyChangedLine, nLineCount);
				_ehLineChangeCommitted.Invoke(this, contentInsertedEventArgs);
			}
			else
			{
				LineChangeCommittedEventArgs lineChangeCommittedEventArgs = new LineChangeCommittedEventArgs(nRecentlyChangedLine);
				_ehLineChangeCommitted.Invoke(this, lineChangeCommittedEventArgs);
			}
		}
		_buffer.RegionManager.Validate(nRecentlyChangedLine);
	}

	internal void TransactionComplete()
	{
		if (_bDelayedUpdate)
		{
			if (_holdPosition != null)
			{
				FirstLine = _fvm.PhysicalToVirtual(_buffer.FindLineByOffset(_holdPosition.Offset));
				_holdPosition = null;
			}
			if (_bDelayedMultilineUpdate)
			{
				UpdateScrollBars();
				UpdateQuickTip(query: false);
				InvalidateScreenLineRange(_chunkCache.FindScreenLineByOffset(_nDelayedRepaintStart, 0), _nLastScreenLine);
				_bDelayedMultilineUpdate = false;
			}
			else
			{
				InvalidateLineRange(_nDelayedRepaintStart, _nDelayedRepaintEnd);
			}
			_bDelayedUpdate = false;
		}
		if (_bDelayedRecalculateLastPhysicalLine)
		{
			int nLastScreenLine = _nLastScreenLine;
			RecalculateLastPhysicalLine();
			InvalidateScreenLineRange(nLastScreenLine, _nLastScreenLine);
			_bDelayedRecalculateLastPhysicalLine = false;
		}
		foreach (QueuedJob queuedJob in _queuedJobs)
		{
			queuedJob();
		}
		_queuedJobs.Clear();
		if (_bDelayedNotifyLineChangedCommitted)
		{
			int nRecentlyChangedLine = _nRecentlyChangedLine;
			_nRecentlyChangedLine = -1;
			if (_ehLineChangeCommitted != null)
			{
				LineChangeCommittedEventArgs lineChangeCommittedEventArgs = new LineChangeCommittedEventArgs(nRecentlyChangedLine);
				_ehLineChangeCommitted.Invoke(this, lineChangeCommittedEventArgs);
			}
			_buffer.RegionManager.Validate(_buffer.LineCount - 1);
			_bDelayedNotifyLineChangedCommitted = false;
		}
	}

	private void _RecalculateLastPhysicalLine(int nLineCount)
	{
		if (nLineCount != 0 || (_properties != null && _properties.Wrap == Wrap.Soft && _fvm.LastVisibleLine - nLineCount <= LastPhysicalLine))
		{
			_bDelayedRecalculateLastPhysicalLine = true;
		}
	}

	private void RepaintAndScroll(int nStartLine, int nLineCount)
	{
		if (nLineCount != 0)
		{
			_bDelayedMultilineUpdate = true;
		}
		if (!_bDelayedUpdate)
		{
			_nDelayedRepaintStart = nStartLine;
			_nDelayedRepaintEnd = nStartLine;
			_bDelayedUpdate = true;
		}
		else
		{
			_nDelayedRepaintStart = Math.Min(_nDelayedRepaintStart, nStartLine);
			_nDelayedRepaintEnd = Math.Max(_nDelayedRepaintEnd, nStartLine);
		}
		if (_holdPosition == null && nStartLine < FirstPhysicalLine)
		{
			if (nStartLine < _fvm.FirstVisibleLine)
			{
				_nLastPhysicalLine = _fvm.VirtualToPhysical(_nFirstLine);
				_bDelayedRecalculateLastPhysicalLine = true;
			}
			else
			{
				int num = _fvm.PhysicalToVirtual(nStartLine);
				int num2 = FirstLine + _fvm.PhysicalToVirtual(Math.Max(0, nStartLine + nLineCount)) - num;
				_holdPosition = new MarkRange(nOffset: (num2 >= 0) ? ((num2 < _fvm.VirtualLineCount) ? _buffer.GetLineStartOffset(_fvm.VirtualToPhysical(num2)) : _buffer.Length) : 0, buffer: _buffer, nLength: 0);
			}
		}
	}

	private bool IsMouseInSelection(MouseEventArgs e)
	{
		int num = XYToOffset(e.X, e.Y, bRound: true);
		foreach (Selection item in _selection)
		{
			if (item.Start <= num && num < item.End)
			{
				return true;
			}
		}
		return false;
	}

	private void DoSingleClick(MouseEventArgs e)
	{
		POINT pt = default(POINT);
		pt.x = e.X;
		pt.y = e.Y;
		if (IsMouseInSelection(e) && _selection.Count > 0 && _selection[0] is RangeSelection && User32.DragDetect(_textArea.Handle, pt))
		{
			try
			{
				string selectedText = GetSelectedText(_selection[0]);
				_nDndSourceOffset = _selection[0].Start;
				_nDndSourceLength = selectedText.Length;
				DataObject dataObject = new DataObject(selectedText);
				OnBeginDragDrop(new BeginDragDropEventArgs(dataObject));
				DragDropEffects effect = _textArea.DoDragDrop(dataObject, DragDropEffects.Copy | DragDropEffects.Move);
				FinishDragDrop(effect);
				return;
			}
			catch
			{
				return;
			}
		}
		if ((Control.ModifierKeys & Keys.Shift) != 0)
		{
			int num = ((Point)OffsetToXY(_nDragStartLine, _buffer.GetLineLength(_nDragStartLine))).X;
			int num2 = 0;
			if (e.X > num)
			{
				num2 = (e.X - num) / _nCharWidth;
				if (e.X % _nCharWidth > _nCharWidth / 2)
				{
					num2++;
				}
			}
			ResizeSelection(MarkPosition, _nDragStart, num2, (Control.ModifierKeys & Keys.Control) != 0);
			MoveCaretPosition(_nDragStart, bDoElectricScroll: false);
			_nDragStartLine = MarkLine;
			_nDragStart = MarkPosition;
			_nDragStartOffset = _nDragStart - _buffer.GetLineStartOffset(_nDragStartLine);
		}
		else
		{
			if (!_bMultiSelect)
			{
				SelectNone();
			}
			MoveCaretPosition(_nDragStart, bDoElectricScroll: false);
			if ((Control.ModifierKeys & Keys.Control) != 0)
			{
				SelectWord();
			}
		}
	}

	private void DoDoubleClick(MouseEventArgs e)
	{
		if (_buffer.GetLineLength(_nDragStartLine) != 0)
		{
			string lineText = _buffer.GetLineText(_nDragStartLine);
			if (_nDragStartOffset == _buffer.GetLineLength(_nDragStartLine))
			{
				_nDragStartOffset--;
			}
			string noWordSep = _buffer.TokenMarker.NoWordSep;
			int num = TextUtilities.FindWordStart(lineText, _nDragStartOffset, noWordSep);
			int num2 = TextUtilities.FindWordEnd(lineText, _nDragStartOffset + 1, noWordSep);
			int lineStartOffset = _buffer.GetLineStartOffset(_nDragStartLine);
			AddToSelection(new RangeSelection(lineStartOffset + num, lineStartOffset + num2));
			MoveCaretPosition(lineStartOffset + num2, bDoElectricScroll: false);
			_bDragged = true;
		}
	}

	private void DoSingleDrag(MouseEventArgs e, bool bRect)
	{
		_bDragged = true;
		int num = XYToOffsetWhenSingleDrag(e.X, Math.Max(0, Math.Min(_textArea.Height, e.Y)), !_properties.BlockCaret && !Overwrite);
		if (num < 0)
		{
			return;
		}
		int num2 = _buffer.FindLineByOffset(num);
		int num3 = 0;
		if (num2 != _nLastPhysicalLine || _chunkCache.LineInfo[_nLastScreenLine].LastSubregion)
		{
			int num4 = ((Point)OffsetToXY(num2, _buffer.GetLineLength(num2))).X;
			if (e.X > num4)
			{
				num3 = (e.X - num4) / _nCharWidth;
				if (e.X % _nCharWidth > _nCharWidth / 2)
				{
					num3++;
				}
			}
		}
		if (_nDragStart > -1)
		{
			ResizeSelection(_nDragStart, num, num3, bRect);
		}
		if (num != _nCaret)
		{
			MoveCaretPositionWhenSingleDrag(num, bDoElectricScroll: false);
		}
		if (bRect && num3 != 0)
		{
			ScrollTo(num2, num - _buffer.GetLineStartOffset(num2) + num3, bDoElectricScroll: false);
		}
	}

	private void DoDoubleDrag(MouseEventArgs e)
	{
		try
		{
			int lineStartOffset = _buffer.GetLineStartOffset(_nDragStartLine);
			int lineLength = _buffer.GetLineLength(_nDragStartLine);
			int num = _nDragStartOffset;
			int num2 = XYToOffset(e.X, Math.Max(0, Math.Min(_textArea.Height, e.Y)), !_properties.BlockCaret && !Overwrite);
			int nLine = _buffer.FindLineByOffset(num2);
			int lineStartOffset2 = _buffer.GetLineStartOffset(nLine);
			int lineLength2 = _buffer.GetLineLength(nLine);
			int num3 = num2 - lineStartOffset2;
			string lineText = _buffer.GetLineText(nLine);
			string lineText2 = _buffer.GetLineText(_nDragStartLine);
			string noWordSep = _buffer.TokenMarker.NoWordSep;
			if (lineStartOffset + _nDragStartOffset > lineStartOffset2 + num3)
			{
				if (num3 != 0 && num3 != lineLength2)
				{
					num3 = TextUtilities.FindWordStart(lineText, num3, noWordSep);
				}
				if (lineLength != 0)
				{
					num = TextUtilities.FindWordEnd(lineText2, num, noWordSep);
				}
			}
			else
			{
				if (num3 != 0 && lineLength2 != 0)
				{
					num3 = TextUtilities.FindWordEnd(lineText, num3, noWordSep);
				}
				if (num != 0 && num != lineLength)
				{
					num = TextUtilities.FindWordStart(lineText2, num, noWordSep);
				}
			}
			if (lineStartOffset2 + num3 != _nCaret)
			{
				ResizeSelection(lineStartOffset + num, lineStartOffset2 + num3, 0, bRect: false);
				MoveCaretPosition(lineStartOffset2 + num3, bDoElectricScroll: false);
			}
		}
		catch
		{
		}
	}

	private void SetHorzScrollBarValues(int nValue, int nExtent, int nMin, int nMax)
	{
		_bDuringUpdateScrollbars = true;
		_horzScrollBar.Minimum = nMin;
		_horzScrollBar.Maximum = nMax;
		_horzScrollBar.SmallChange = nExtent / 4;
		_horzScrollBar.LargeChange = nExtent;
		_horzScrollBar.Value = nValue;
		if (!_bSingleLine)
		{
			bool visible = _horzScrollBar.Visible;
			_horzScrollBar.Visible = nMax >= nExtent;
			if (visible != _horzScrollBar.Visible)
			{
				DoLayout();
			}
		}
		_bDuringUpdateScrollbars = false;
	}

	private void SetVertScrollBarValues(int nValue, int nExtent, int nMin, int nMax)
	{
		_bDuringUpdateScrollbars = true;
		_vertScrollBar.Minimum = nMin;
		_vertScrollBar.Maximum = nMax;
		_vertScrollBar.SmallChange = 1;
		_vertScrollBar.LargeChange = nExtent;
		_vertScrollBar.Value = nValue;
		if (!_bSingleLine)
		{
			bool visible = _vertScrollBar.Visible;
			_vertScrollBar.Visible = nMax >= nExtent;
			if (visible != _vertScrollBar.Visible)
			{
				DoLayout();
			}
		}
		_bDuringUpdateScrollbars = false;
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && !_bDisposing)
		{
			_bDisposing = true;
			DetachFromEvents();
			if (_zoomButton != null)
			{
				_zoomButton.Image = null;
			}
			if (_zoomIcon != null)
			{
				_zoomIcon.Dispose();
				_zoomIcon = null;
			}
			if (components != null)
			{
				components.Dispose();
			}
			if (_quickTip != null)
			{
				_quickTip.Dispose();
				_quickTip = null;
			}
			if (_textArea != null)
			{
				_textArea.Dispose();
				_textArea = null;
			}
			if (_margin != null)
			{
				_margin.Dispose();
				_margin = null;
			}
			if (_horzScrollBar != null)
			{
				_horzScrollBar.Dispose();
				_horzScrollBar = null;
			}
			if (_vertScrollBar != null)
			{
				_vertScrollBar.Dispose();
				_vertScrollBar = null;
			}
			if (_properties != null)
			{
				_properties.Dispose();
				_properties = null;
			}
			if (_caretTimer != null)
			{
				_caretTimer.Dispose();
				_caretTimer = null;
			}
		}
		base.Dispose(disposing);
	}

	protected override void OnGotFocus(EventArgs e)
	{
		try
		{
			base.OnGotFocus(e);
			if (!_bBufferChanging)
			{
				if (_blockStartLine != -1 && _blockEndLine != -1)
				{
					InvalidateLineRange(_blockStartLine, _blockEndLine);
				}
				else
				{
					InvalidateLine(_nCaretLine);
				}
			}
		}
		catch (Exception ex)
		{
			Log.Error("InoControls.SynEdControl.OnGotFocus::" + ex.Message);
		}
	}

	protected override void OnLostFocus(EventArgs e)
	{
		try
		{
			base.OnLostFocus(e);
			if (_blockStartLine != -1 && _blockEndLine != -1)
			{
				InvalidateLineRange(_blockStartLine, _blockEndLine);
			}
			else
			{
				InvalidateLine(_nCaretLine);
			}
		}
		catch (Exception ex)
		{
			Log.Error("InoControls.SynEdControl.OnLostFocus::" + ex.Message);
		}
	}

	protected override void OnLeave(EventArgs e)
	{
		base.OnLeave(e);
		CloseIntelliSense(bEscape: true);
		CloseQuickTip();
	}

	protected override void OnSizeChanged(EventArgs e)
	{
		base.OnSizeChanged(e);
		if (!_bDuringUpdateScrollbars)
		{
			DoLayout();
		}
	}

	private void DoLayout()
	{
		if (!_bDisposing && _bIsHandleExisting)
		{
			int num = (_vertScrollBar.Visible ? _vertScrollBar.Width : 0);
			int num2 = (_horzScrollBar.Visible ? _horzScrollBar.Height : 0);
			int num3 = (_margin.Visible ? (Properties.MarginLineNumbers ? _margin.TotalWidth : _margin.WidthWithoutLineNo) : 0);
			_textArea.Left = num3;
			_textArea.Top = 0;
			_textArea.Width = base.Width - num - num3;
			_textArea.Height = base.Height - num2;
			_margin.Left = 0;
			_margin.Top = 0;
			_margin.Width = num3;
			_margin.Height = base.Height - num2;
			_horzScrollBar.Left = 0;
			_horzScrollBar.Top = base.Height - num2;
			_horzScrollBar.Width = base.Width - num;
			_vertScrollBar.Left = base.Width - num;
			_vertScrollBar.Top = 0;
			_vertScrollBar.Height = base.Height - num2;
		}
	}

	internal void PropertiesChanged()
	{
		if (_bInPropertiesChanged || !_bIsHandleExisting || !(!_bDisposing & !SuppressPropertyChanged))
		{
			return;
		}
		try
		{
			_bInPropertiesChanged = true;
			_textArea.PropertiesChanged();
			_margin.PropertiesChanged();
			switch (_properties.Folding)
			{
			case Folding.Keyword:
				_buffer.FoldHandler = new KeywordsFoldHandler(_buffer.TokenMarker.GetFoldKeywords());
				break;
			case Folding.Indent:
				_buffer.FoldHandler = new IndentFoldHandler();
				break;
			case Folding.CodeControl:
				_buffer.FoldHandler = new ExplicitFoldHandler();
				break;
			default:
				_buffer.FoldHandler = null;
				break;
			}
			using Graphics graphics = _textArea.CreateGraphics();
			_nCharWidth = TextRenderer.GetWidth(graphics, _properties.SyntaxStyles[Token.NULL].FontHandle, " ");
			_nTabWidth = _properties.TabSize * _nCharWidth;
			int maxLineLength = _properties.MaxLineLength;
			if (maxLineLength <= 0)
			{
				if (_properties.Wrap == Wrap.Soft)
				{
					_bWrapToWidth = true;
					_nWrapMargin = _textArea.Width - 3 * _nCharWidth;
				}
				else
				{
					_bWrapToWidth = false;
					_nWrapMargin = 0;
				}
			}
			else
			{
				string stText = new string(' ', maxLineLength);
				_bWrapToWidth = false;
				_nWrapMargin = TextRenderer.GetWidth(graphics, _properties.SyntaxStyles[Token.NULL].FontHandle, stText);
			}
			_nMaxHorizontalScrollWidth = 0;
			UpdateScrollBars();
			UpdateQuickTip(query: false);
			_chunkCache.InvalidateAll();
			_textArea.Repaint();
			_margin.Repaint();
		}
		finally
		{
			_bInPropertiesChanged = false;
		}
	}

	protected override void OnHandleCreated(EventArgs e)
	{
		base.OnHandleCreated(e);
		_bIsHandleExisting = true;
		PropertiesChanged();
		DoLayout();
		_caretTimer.Start();
		UpdateZoomBottonsBounds();
	}

	protected override void OnHandleDestroyed(EventArgs e)
	{
		if (_caretTimer != null)
		{
			_caretTimer.Stop();
		}
		if (!base.RecreatingHandle)
		{
			Application.Idle -= OnIdle;
		}
		_bIsHandleExisting = false;
		base.OnHandleDestroyed(e);
	}

	private void OnVertScrollBarValueChanged(object sender, EventArgs e)
	{
		if (_bScrollBarsInitialized)
		{
			FirstLine = _vertScrollBar.Value;
		}
	}

	private void OnHorzScrollBarValueChanged(object sender, EventArgs e)
	{
		if (_bScrollBarsInitialized)
		{
			HorizontalOffset = -_horzScrollBar.Value;
		}
	}

	private void OnTextAreaMouseDown(object sender, MouseEventArgs e)
	{
		_nSubsequentHome = 0;
		_nSubsequentEnd = 0;
		Focus();
		CloseQuickTip();
		_bBlink = true;
		InvalidateLine(_nCaretLine);
		_nDragStart = XYToOffset(e.X, e.Y, !_properties.BlockCaret && !Overwrite);
		if (_nDragStart < 0)
		{
			return;
		}
		_nDragStartLine = _buffer.FindLineByOffset(_nDragStart);
		_nDragStartOffset = _nDragStart - _buffer.GetLineStartOffset(_nDragStartLine);
		_bDragged = false;
		_nClickCount = e.Clicks;
		if (e.Button == MouseButtons.Right)
		{
			if (_nClickCount == 1 && !IsMouseInSelection(e))
			{
				DoSingleClick(e);
			}
			OnTextAreaContextMenu(new ContextMenuEventArgs(invokedByKeyboard: false));
		}
		else if (_nClickCount == 1)
		{
			DoSingleClick(e);
		}
		else
		{
			DoDoubleClick(e);
		}
	}

	private void OnTextAreaMouseMove(object sender, MouseEventArgs e)
	{
		try
		{
			_textArea.Cursor = (IsMouseInSelection(e) ? System.Windows.Forms.Cursors.Arrow : System.Windows.Forms.Cursors.IBeam);
			if (e.Button != MouseButtons.Left)
			{
				return;
			}
			if (e.Y < 0)
			{
				FirstLine--;
			}
			else if (e.Y >= _textArea.Height)
			{
				FirstLine++;
			}
			if (_nClickCount != 0)
			{
				if (_nClickCount == 1)
				{
					DoSingleDrag(e, (Control.ModifierKeys & Keys.Alt) != 0);
				}
				else
				{
					DoDoubleDrag(e);
				}
			}
		}
		catch (Exception ex)
		{
			Log.Error(ex.Message + "\r\n" + ex.StackTrace);
		}
	}

	private void OnTextAreaMouseUp(object sender, MouseEventArgs e)
	{
		_nClickCount = 0;
		if ((Control.ModifierKeys & Keys.Control) == 0 || _bDragged || XYToOffset(e.X, e.Y, bRound: false) == _buffer.Length)
		{
			_bDragged = false;
		}
	}

	private void OnTextAreaMouseWheel(object sender, MouseEventArgs e)
	{
		if ((Control.ModifierKeys & Keys.Control) != 0 || _intellisense != null)
		{
			return;
		}
		int num = e.Delta * SystemInformation.MouseWheelScrollLines / 120;
		if (num < 0)
		{
			for (int i = 0; i < -num; i++)
			{
				ScrollDownLine();
			}
		}
		else
		{
			for (int j = 0; j < num; j++)
			{
				ScrollUpLine();
			}
		}
		if (e is HandledMouseEventArgs)
		{
			((HandledMouseEventArgs)e).Handled = true;
		}
	}

	private DragDropEffects GetTextAreaDragDropEffects(DragEventArgs e)
	{
		IDataObject data = e.Data;
		if (data == null)
		{
			return DragDropEffects.None;
		}
		if (data.GetDataPresent(typeof(string)))
		{
			bool flag = (e.KeyState & 8) == 8;
			bool flag2 = false;
			if (e.Data != null && e.Data.GetDataPresent("AP_ST_DragDropData"))
			{
				string[] array = ((string)e.Data.GetData("AP_ST_DragDropData")).Split(';');
				if (array.Length != 0 && int.TryParse(array[0], out var result) && GetHashCode() != result)
				{
					flag2 = true;
				}
			}
			if (flag2)
			{
				flag = (e.KeyState & 8) != 8;
			}
			if (!flag)
			{
				return DragDropEffects.Move;
			}
			return DragDropEffects.Copy;
		}
		QueryTextAreaDragDropEffectsEventArgs queryTextAreaDragDropEffectsEventArgs = new QueryTextAreaDragDropEffectsEventArgs(data);
		OnQueryTextAreaDragDropEffects(queryTextAreaDragDropEffectsEventArgs);
		return queryTextAreaDragDropEffectsEventArgs.DragDropEffect;
	}

	private void OnQueryTextAreaDragDropEffects(QueryTextAreaDragDropEffectsEventArgs args)
	{
		if (_queryTextAreaDragDropEffects != null)
		{
			_queryTextAreaDragDropEffects.Invoke(this, args);
		}
	}

	private bool TextAreaSupportDragDrop(DragEventArgs e)
	{
		return GetTextAreaDragDropEffects(e) != DragDropEffects.None;
	}

	private void OnTextAreaDragOver(object sender, DragEventArgs e)
	{
		if (_buffer.ReadOnly)
		{
			e.Effect = DragDropEffects.None;
		}
		else if (TextAreaSupportDragDrop(e))
		{
			e.Effect = GetTextAreaDragDropEffects(e);
			if (_nDndCaretLine >= 0)
			{
				InvalidateLine(_nDndCaretLine);
			}
			Point p = new Point(e.X, e.Y);
			p = _textArea.PointToClient(p);
			if (p.Y < _textArea.LineHeight)
			{
				FirstLine--;
			}
			else if (p.Y >= _textArea.Height - _textArea.LineHeight)
			{
				FirstLine++;
			}
			_nDndCaret = XYToOffset(p.X, p.Y, !_properties.BlockCaret && !Overwrite);
			if (_nDndCaret >= 0)
			{
				_nDndCaretLine = _buffer.FindLineByOffset(_nDndCaret);
			}
			else
			{
				_nDndCaretLine = -1;
			}
			if (_nDndCaretLine >= 0)
			{
				InvalidateLine(_nDndCaretLine);
			}
		}
	}

	private void OnTextAreaGiveFeedback(object sender, GiveFeedbackEventArgs e)
	{
	}

	private void OnTextAreaDragDrop(object sender, DragEventArgs e)
	{
		try
		{
			_duringTextAreaDrapDrop = true;
			_buffer.BeginCompoundAction();
			if ((e.KeyState & 8) != 8)
			{
				if (_nDndSourceOffset >= 0 && _nDndSourceLength >= 0 && !IsDndCaretInSelection())
				{
					_buffer.Remove(_nDndSourceOffset, _nDndSourceLength);
					if (_nDndCaret >= _nDndSourceOffset)
					{
						_nDndCaret -= _nDndSourceLength;
					}
				}
				_nDndSourceOffset = -1;
				_nDndSourceLength = -1;
			}
			if (!TextAreaSupportDragDrop(e) || _nDndCaret < 0)
			{
				return;
			}
			bool dataPresent = e.Data.GetDataPresent(typeof(string));
			if (!dataPresent || !IsDndCaretInSelection())
			{
				string text = (dataPresent ? ((string)e.Data.GetData(typeof(string))) : string.Empty);
				QueryTextToDropEventArgs3 queryTextToDropEventArgs = new QueryTextToDropEventArgs3(text, _nDndCaret, e.Data);
				OnTextAreaQueryTextToDrop(queryTextToDropEventArgs);
				if (queryTextToDropEventArgs.TextToDrop != null)
				{
					text = queryTextToDropEventArgs.TextToDrop;
				}
				_buffer.Insert(_nDndCaret, text);
				int num = -1;
				int num2 = 0;
				if (queryTextToDropEventArgs.SelectionStart >= 0 && queryTextToDropEventArgs.SelectionLength >= 0)
				{
					num = queryTextToDropEventArgs.SelectionStart;
					num2 = queryTextToDropEventArgs.SelectionLength;
				}
				else
				{
					num = _nDndCaret;
					num2 = text.Length;
				}
				Selection selection = new RangeSelection(num, num + num2);
				SetSelection(selection);
				MoveCaretPosition(num + num2);
				InvalidateLine(_nDndCaretLine);
			}
			_nDndCaret = -1;
			_nDndCaretLine = -1;
		}
		finally
		{
			_buffer.EndCompoundAction();
			_duringTextAreaDrapDrop = false;
		}
	}

	private void OnTextAreaDragEnter(object sender, DragEventArgs e)
	{
	}

	private void OnTextAreaDragLeave(object sender, EventArgs e)
	{
		if (_nDndCaretLine >= 0)
		{
			InvalidateLine(_nDndCaretLine);
		}
		_nDndCaret = -1;
		_nDndCaretLine = -1;
	}

	private void FinishDragDrop(DragDropEffects effect)
	{
		if (effect == DragDropEffects.Move && _nDndSourceOffset >= 0 && _nDndSourceLength >= 0 && !IsDndCaretInSelection())
		{
			_buffer.Remove(_nDndSourceOffset, _nDndSourceLength);
			if (_nDndCaret >= _nDndSourceOffset)
			{
				_nDndCaret -= _nDndSourceLength;
			}
		}
		_nDndSourceOffset = -1;
		_nDndSourceLength = -1;
		_nDndCaret = -1;
		_nDndCaretLine = -1;
	}

	private void OnCaretTimerTick(object sender, EventArgs e)
	{
		try
		{
			BlinkCaret();
		}
		catch
		{
		}
	}

	private void OnIdle(object sender, EventArgs e)
	{
		if (base.ContainsFocus != _bContainsFocus)
		{
			_bContainsFocus = base.ContainsFocus;
			if (_margin != null)
			{
				_margin.Repaint();
			}
			if (_textArea != null)
			{
				_textArea.Repaint();
			}
		}
	}

	private void OnMarginMouseDown(object sender, MouseEventArgs e)
	{
		if (e.Button == MouseButtons.Right)
		{
			OnMarginContextMenu(EventArgs.Empty);
			return;
		}
		int num = e.Y / _textArea.LineHeight;
		_chunkCache.UpdateChunksUpTo(num);
		int num2 = ((_chunkCache.LineInfo.Length > num) ? _chunkCache.LineInfo[num].PhysicalLine : (-1));
		if (num2 == -1)
		{
			return;
		}
		if (_margin.IsInLineNoArea(e.X))
		{
			_marginDragStartLine = num2;
			int lineStartOffset = _buffer.GetLineStartOffset(num2);
			int lineEndOffset = _buffer.GetLineEndOffset(num2);
			RangeSelection selection = new RangeSelection(lineStartOffset, lineEndOffset);
			SelectNone();
			SetSelection(selection);
			MoveCaretPosition(lineEndOffset);
		}
		else
		{
			if (!_buffer.IsFoldStart(num2) || !_margin.IsInFoldArea(e.X))
			{
				return;
			}
			ClickAction clickAction = ClickAction.None;
			if (Control.ModifierKeys == Keys.Shift)
			{
				clickAction = _properties.MarginShiftClickAction;
			}
			else if (Control.ModifierKeys == Keys.Control)
			{
				clickAction = _properties.MarginControlClickAction;
			}
			else if (Control.ModifierKeys == Keys.Alt)
			{
				clickAction = _properties.MarginAltClickAction;
			}
			else if (Control.ModifierKeys == Keys.None)
			{
				clickAction = _properties.MarginClickAction;
			}
			switch (clickAction)
			{
			case ClickAction.SelectFold:
				_fvm.ExpandFold(num2, bFully: true);
				SelectFold(num2);
				break;
			case ClickAction.ToggleFoldFully:
				if (_fvm.IsLineVisible(num2 + 1))
				{
					_fvm.CollapseFold(num2);
				}
				else
				{
					_fvm.ExpandFold(num2, bFully: true);
				}
				break;
			case ClickAction.ToggleFold:
				if (_fvm.IsLineVisible(num2 + 1))
				{
					_fvm.CollapseFold(num2);
				}
				else
				{
					_fvm.ExpandFold(num2, bFully: false);
				}
				break;
			}
		}
	}

	private void OnMarginMouseWheel(object sender, MouseEventArgs e)
	{
		if (_intellisense != null)
		{
			return;
		}
		int num = e.Delta * SystemInformation.MouseWheelScrollLines / 120;
		if (num < 0)
		{
			for (int i = 0; i < -num; i++)
			{
				ScrollDownLine();
			}
		}
		else
		{
			for (int j = 0; j < num; j++)
			{
				ScrollUpLine();
			}
		}
	}

	internal void NotifyMarkInserted(int nOffset, int nLength)
	{
		int num = _buffer.FindLineByOffset(nOffset);
		int num2 = _buffer.FindLineByOffset(nOffset + nLength);
		RepaintAndScroll(num, num2 - num + 1);
		if (!_buffer.TransactionInProgress)
		{
			TransactionComplete();
		}
		if (_ehMarkInserted != null)
		{
			MarkChangedEventArgs markChangedEventArgs = new MarkChangedEventArgs(nOffset, nLength);
			_ehMarkInserted.Invoke(this, markChangedEventArgs);
		}
	}

	internal void NotifyMarkRemoved(int nOffset, int nLength)
	{
		int num = _buffer.FindLineByOffset(nOffset);
		int num2 = _buffer.FindLineByOffset(nOffset + nLength);
		RepaintAndScroll(num, num2 - num + 1);
		if (!_buffer.TransactionInProgress)
		{
			TransactionComplete();
		}
		if (_ehMarkRemoved != null)
		{
			MarkChangedEventArgs markChangedEventArgs = new MarkChangedEventArgs(nOffset, nLength);
			_ehMarkRemoved.Invoke(this, markChangedEventArgs);
		}
	}

	private bool IsDndCaretInSelection()
	{
		foreach (Selection item in _selection)
		{
			if (item.Start <= _nDndCaret && _nDndCaret < item.End)
			{
				return true;
			}
		}
		return false;
	}

	public bool CloseIntelliSense(bool bEscape)
	{
		if (_intellisense != null)
		{
			_intellisense.Close(bEscape);
		}
		return false;
	}

	public bool OpenIntelliSense(int nPosition, IntelliSenseItem[] isits, ThemeProperties themeProperties = null)
	{
		if (_bDuringUserInput)
		{
			return false;
		}
		try
		{
			if (_intellisense != null)
			{
				_intellisense.Close(bEscape: true);
			}
			_intellisense = new IntelliSenseView();
			_intellisensePosition = nPosition;
			_intellisense.Initialize(this, isits, themeProperties);
			Point primaryLocationDropDown;
			Point point = (primaryLocationDropDown = PointToClient(_textArea.PointToScreen((Point)OffsetToXY(nPosition))));
			primaryLocationDropDown.Y += _textArea.LineHeight;
			if (_quickTipSize.Height > 0)
			{
				primaryLocationDropDown.Y += _quickTipSize.Height;
			}
			Point secondaryLocationDropUp = point;
			_intellisense.Show(primaryLocationDropDown, secondaryLocationDropUp, 600);
			_intellisense.Done += OnIntelliSenseDone;
		}
		catch
		{
			_intellisense = null;
			_intellisensePosition = -1;
		}
		return false;
	}

	private void OnIntelliSenseDone(object sender, IntelliSenseEventArgs e)
	{
		try
		{
			if (_intellisense == null)
			{
				return;
			}
			_intellisense.Done -= OnIntelliSenseDone;
			if (e.SelectedItem != null && !_buffer.TokenMarker.ProcessIntelliSenseItem(e.SelectedItem))
			{
				int caretPosition = CaretPosition;
				int nLineToken;
				Token token = _buffer.TokenMarker.FindPreSelectionToken(this, CaretPosition, out nLineToken);
				int nLine = FindPhysicalLineByScreenLine(FindScreenLineByOffset(IntelliSensePosition));
				int num = _intellisensePosition;
				if (token != null)
				{
					num = Buffer.GetLineStartOffset(nLine) + token.Offset;
				}
				string text = e.SelectedItem.InsertionText ?? string.Empty;
				if (_selection != null && _selection.Count > 0 && _selection[0] is RectSelection)
				{
					_intellisense = null;
					_intellisensePosition = -1;
					_bDuringUserInput = true;
					string text2 = text.Substring(caretPosition - num);
					foreach (char ch in text2)
					{
						UserInput(ch);
					}
					_bDuringUserInput = false;
					MoveCaretPosition(num + text.Length);
				}
				else
				{
					Selection selection;
					if (token != null && _buffer.TokenMarker.ReplaceIntelliSenseToken(this, token))
					{
						selection = new RangeSelection(num, num + token.Length);
					}
					else
					{
						selection = new RangeSelection(num, num);
						RegisterRecentIntellisenseComponentEventArgs e2 = new RegisterRecentIntellisenseComponentEventArgs(text);
						OnRegisterRecentIntellisenseComponent(e2);
					}
					SetSelectedText(selection, text);
					SetCaretPosition(num + text.Length, bDoElectricScroll: false);
				}
			}
			_intellisense = null;
			_intellisensePosition = -1;
		}
		catch (Exception ex)
		{
			Log.Error(ex.Message + "\r\n" + ex.StackTrace);
		}
	}

	protected virtual void OnMarginContextMenu(EventArgs e)
	{
		if (_ehMarginContextMenu != null)
		{
			_ehMarginContextMenu.Invoke(this, e);
		}
	}

	protected virtual void OnTextAreaContextMenu(EventArgs e)
	{
		if (_ehTextAreaContextMenu != null)
		{
			_ehTextAreaContextMenu.Invoke(this, e);
		}
	}

	protected override void WndProc(ref Message m)
	{
		if (m.Msg == 532)
		{
			_vertScrollBar.ForceRecreateHandle();
			_horzScrollBar.ForceRecreateHandle();
		}
		else if (m.Msg == 61 && m.LParam == new IntPtr(-25))
		{
			m.Result = AutomationInteropProvider.ReturnRawElementProvider(base.Handle, m.WParam, m.LParam, Provider);
		}
		else
		{
			base.WndProc(ref m);
		}
	}

	private void OnTextAreaKeyUp(object sender, KeyEventArgs e)
	{
		if (e.KeyCode == Keys.Apps)
		{
			OnTextAreaContextMenu(new ContextMenuEventArgs(invokedByKeyboard: true));
		}
	}

	private void OnMarginKeyUp(object sender, KeyEventArgs e)
	{
		if (e.KeyCode == Keys.Apps)
		{
			OnMarginContextMenu(new ContextMenuEventArgs(invokedByKeyboard: true));
		}
	}

	private void OnMarginMouseMove(object sender, MouseEventArgs e)
	{
		if (_margin.IsInLineNoArea(e.X))
		{
			Cursor = ALT_CURSOR;
			if (_marginDragStartLine < 0)
			{
				return;
			}
			int i;
			for (i = e.Y / _textArea.LineHeight; i < 0; i++)
			{
				ScrollUpLine();
			}
			_chunkCache.UpdateChunksUpTo(i);
			int num = -1;
			if (i < _chunkCache.LineInfo.Length)
			{
				num = _chunkCache.LineInfo[i].PhysicalLine;
			}
			if (num != -1)
			{
				if (num < _marginDragStartLine)
				{
					int lineStartOffset = _buffer.GetLineStartOffset(num);
					int nEnd = _buffer.GetLineEndOffset(_marginDragStartLine) - 1;
					RangeSelection selection = new RangeSelection(lineStartOffset, nEnd);
					SelectNone();
					SetSelection(selection);
					MoveCaretPosition(lineStartOffset);
				}
				else
				{
					int lineStartOffset2 = _buffer.GetLineStartOffset(_marginDragStartLine);
					int lineEndOffset = _buffer.GetLineEndOffset(num);
					RangeSelection selection2 = new RangeSelection(lineStartOffset2, lineEndOffset);
					SelectNone();
					SetSelection(selection2);
					MoveCaretPosition(lineEndOffset);
				}
			}
		}
		else
		{
			Cursor = System.Windows.Forms.Cursors.Arrow;
		}
	}

	private void OnMarginMouseUp(object sender, MouseEventArgs e)
	{
		_marginDragStartLine = -1;
	}

	[DllImport("user32.dll")]
	[return: MarshalAs(UnmanagedType.Bool)]
	private static extern bool GetIconInfo(IntPtr hIcon, ref IconInfo pIconInfo);

	[DllImport("user32.dll")]
	private static extern IntPtr CreateIconIndirect(ref IconInfo icon);

	public void DisplayQuickTip(QuickTipData data, int position)
	{
		_quickTipData = data;
		_quickTipPosition = position;
		_quickTipPoint = Point.Empty;
		_quickTipSize = Size.Empty;
		UpdateQuickTip(query: false);
	}

	public void CloseQuickTip()
	{
		_quickTipData = null;
		_quickTipPosition = -1;
		_quickTipPoint = Point.Empty;
		_quickTipSize = Size.Empty;
		UpdateQuickTip(query: false);
	}

	private void UpdateQuickTip(bool query)
	{
		if (!_bIsHandleExisting)
		{
			return;
		}
		QuickTipData quickTipData = _quickTipData;
		Point quickTipPoint = _quickTipPoint;
		if (query && _quickTipData != null && _quickTipPosition >= 0 && !_buffer.TokenMarker.QueryContinueQuickTip(this, _nCaret, ref _quickTipData, ref _quickTipPosition))
		{
			_quickTipData = null;
			_quickTipPosition = -1;
		}
		if (_quickTipData != null && _quickTipPosition >= 0)
		{
			try
			{
				_chunkCache.UpdateChunksUpTo(CaretLine);
				_quickTipPoint = PointToClient(_textArea.PointToScreen((Point)OffsetToXY(_quickTipPosition)));
				_quickTipPoint.Y += _textArea.LineHeight;
				Point point = PointToClient(_textArea.PointToScreen((Point)OffsetToXY(CaretPosition)));
				point.Y += _textArea.LineHeight;
				if (point.Y > _quickTipPoint.Y)
				{
					_quickTipPoint.Y = point.Y;
				}
				CalculateQuickTipSize();
				if (_textArea.PointToScreen(_quickTipPoint).Y + _quickTipSize.Height > Screen.PrimaryScreen.WorkingArea.Bottom)
				{
					Point point2 = PointToClient(_textArea.PointToScreen((Point)OffsetToXY(_quickTipPosition)));
					_quickTipPoint.Y = point2.Y - _quickTipSize.Height - 4;
				}
				if (!object.Equals(quickTipData, _quickTipData) || quickTipPoint != _quickTipPoint)
				{
					_quickTip.Show("<quicktip>", this, _quickTipPoint);
				}
				return;
			}
			catch
			{
				return;
			}
		}
		_quickTip.Hide(this);
		_quickTipPoint = Point.Empty;
		_quickTipSize = Size.Empty;
	}

	private void OnQuickTipDraw(object sender, DrawToolTipEventArgs e)
	{
		e.DrawBackground();
		e.DrawBorder();
		StringFormat stringFormat = new StringFormat();
		stringFormat.Alignment = StringAlignment.Near;
		stringFormat.FormatFlags = StringFormatFlags.NoWrap;
		stringFormat.HotkeyPrefix = HotkeyPrefix.None;
		stringFormat.LineAlignment = StringAlignment.Near;
		stringFormat.Trimming = StringTrimming.EllipsisCharacter;
		if (_quickTipData == null)
		{
			return;
		}
		foreach (QuickTipHeaderLine headerLine in _quickTipData.HeaderLines)
		{
			using Font font = new Font(Font, headerLine.FontStyle);
			e.Graphics.DrawString(headerLine.Text ?? string.Empty, font, SystemBrushes.InfoText, headerLine.LayoutRectangle, stringFormat);
		}
		foreach (QuickTipParameterLine parameterLine in _quickTipData.ParameterLines)
		{
			foreach (QuickTipParameterCell parameterCell in parameterLine.ParameterCells)
			{
				using Font font2 = new Font(Font, parameterCell.FontStyle);
				e.Graphics.DrawString(parameterCell.Text ?? string.Empty, font2, SystemBrushes.InfoText, parameterCell.LayoutRectangle, stringFormat);
			}
		}
	}

	private void CalculateQuickTipSize()
	{
		using Graphics graphics = CreateGraphics();
		int num = Font.Height;
		if (_quickTipData == null)
		{
			return;
		}
		int num2 = 0;
		foreach (QuickTipHeaderLine headerLine in _quickTipData.HeaderLines)
		{
			using Font font = new Font(Font, headerLine.FontStyle);
			headerLine.X = 0;
			headerLine.Y = 0;
			headerLine.Width = graphics.MeasureString(headerLine.Text, font).ToSize().Width + 8;
			headerLine.Height = num;
			num2 = Math.Max(num2, headerLine.LayoutRectangle.Width);
		}
		LList<int> lList = new LList<int>();
		foreach (QuickTipParameterLine parameterLine in _quickTipData.ParameterLines)
		{
			for (int i = 0; i < parameterLine.ParameterCellCount; i++)
			{
				while (lList.Count <= i)
				{
					lList.Add(0);
				}
				QuickTipParameterCell parameterCell = parameterLine.GetParameterCell(i);
				using Font font2 = new Font(Font, parameterCell.FontStyle);
				parameterCell.X = 0;
				parameterCell.Y = 0;
				parameterCell.Width = graphics.MeasureString(parameterCell.Text, font2).ToSize().Width + 8;
				parameterCell.Height = num;
				lList[i] = Math.Max(lList[i], parameterCell.LayoutRectangle.Width);
			}
		}
		int num3 = 0;
		foreach (int item in lList)
		{
			num3 += item;
		}
		int num4 = Math.Max(num2, num3);
		if (num4 > 2 * Screen.PrimaryScreen.WorkingArea.Width / 3)
		{
			num4 = 2 * Screen.PrimaryScreen.WorkingArea.Width / 3;
			foreach (QuickTipHeaderLine headerLine2 in _quickTipData.HeaderLines)
			{
				if (headerLine2.Width > num4)
				{
					headerLine2.Width = num4;
				}
			}
			foreach (QuickTipParameterLine parameterLine2 in _quickTipData.ParameterLines)
			{
				foreach (QuickTipParameterCell parameterCell3 in parameterLine2.ParameterCells)
				{
					if (parameterCell3.Width > num4 / lList.Count)
					{
						parameterCell3.Width = num4 / lList.Count;
					}
				}
			}
			if (num2 > num4)
			{
				num2 = num4;
			}
			for (int j = 0; j < lList.Count; j++)
			{
				if (lList[j] > num4 / lList.Count)
				{
					lList[j] = num4 / lList.Count;
				}
			}
			num3 = 0;
			foreach (int item2 in lList)
			{
				num3 += item2;
			}
			num4 = Math.Max(num2, num3);
		}
		int num5 = 4;
		foreach (QuickTipHeaderLine headerLine3 in _quickTipData.HeaderLines)
		{
			headerLine3.X = 4;
			headerLine3.Y = num5;
			num5 += num;
		}
		foreach (QuickTipParameterLine parameterLine3 in _quickTipData.ParameterLines)
		{
			num5 += num;
			for (int k = 0; k < parameterLine3.ParameterCellCount; k++)
			{
				QuickTipParameterCell parameterCell2 = parameterLine3.GetParameterCell(k);
				int num6 = 4;
				for (int l = 0; l < k; l++)
				{
					num6 += lList[l];
				}
				parameterCell2.X = num6;
				parameterCell2.Y = num5;
			}
		}
		_quickTipSize = new Size(num4 + 8, num5 + num + 4);
	}

	private void OnQuickTipPopup(object sender, PopupEventArgs e)
	{
		e.ToolTipSize = _quickTipSize;
	}

	protected virtual void OnBeginDragDrop(BeginDragDropEventArgs e)
	{
		if (_ehTextAreaBeginDragDrop != null)
		{
			_ehTextAreaBeginDragDrop.Invoke(this, e);
		}
	}

	protected virtual void OnTextAreaQueryTextToDrop(QueryTextToDropEventArgs e)
	{
		if (_ehTextAreaQueryTextToDrop != null)
		{
			_ehTextAreaQueryTextToDrop.Invoke(this, e);
		}
	}

	protected virtual void OnZoomFactorChanged(EventArgs e)
	{
		if (_ehZoomFactorChanged != null)
		{
			_ehZoomFactorChanged.Invoke(this, e);
		}
	}

	private void OnCustomZoomClick(object sender, EventArgs e)
	{
		(sender as CommandBarCheckBox).IsChecked = true;
	}

	private void OnDefaultZoomClick(object sender, EventArgs e)
	{
		CommandBarCheckBox commandBarCheckBox = sender as CommandBarCheckBox;
		commandBarCheckBox.IsChecked = true;
		DefaultZoomValues.TryGetValue(commandBarCheckBox.Text, out var value);
		ZoomFactor = value;
	}

	private void OnZoomArbitrary(object sender, EventArgs e)
	{
		ZoomDialog zoomDialog = new ZoomDialog();
		zoomDialog.ZoomFactor = ZoomFactor;
		if (zoomDialog.ShowDialog(this) == DialogResult.OK)
		{
			ZoomFactor = zoomDialog.ZoomFactor;
		}
	}

	private static ZoomDirection GetZoomDirection(int nMouseDelta)
	{
		if (Math.Sign(nMouseDelta) < 0)
		{
			return ZoomDirection.Down;
		}
		if (Math.Sign(nMouseDelta) > 0)
		{
			return ZoomDirection.Up;
		}
		return ZoomDirection.None;
	}

	private void ZoomByMouseWheel(ZoomDirection zoomDirection)
	{
		if (!ShowZoomButtons)
		{
			return;
		}
		double num = Math.Round(ZoomFactor, 1);
		switch (zoomDirection)
		{
		case ZoomDirection.Up:
			if (num < 4.0)
			{
				ZoomFactor += 0.1f;
			}
			break;
		case ZoomDirection.Down:
			if (num > 0.10000000149011612)
			{
				ZoomFactor -= 0.1f;
			}
			break;
		}
		if (ZoomFactor > 4f)
		{
			ZoomFactor = 4f;
		}
		if (ZoomFactor < 0.1f)
		{
			ZoomFactor = 0.1f;
		}
	}

	public void HandleZoomByMouseWheel(int nMouseDelta)
	{
		ZoomDirection zoomDirection = GetZoomDirection(nMouseDelta);
		ZoomByMouseWheel(zoomDirection);
	}

	protected override void OnMouseWheel(MouseEventArgs e)
	{
		if ((Control.ModifierKeys & Keys.Control) != 0)
		{
			HandleZoomByMouseWheel(e.Delta);
		}
		else
		{
			base.OnMouseWheel(e);
		}
	}

	private void OnZoomButtonClick(object sender, EventArgs e)
	{
		Point pos = PointToClient(Control.MousePosition);
		_zoomContextMenu.Show(this, pos);
	}

	private void OnRegisterRecentIntellisenseComponent(RegisterRecentIntellisenseComponentEventArgs e)
	{
		if (_ehIntellisenseRecentComponentRegistry != null)
		{
			_ehIntellisenseRecentComponentRegistry.Invoke(this, e);
		}
	}

	internal void RaiseChunkCacheUpdateEvent(ChunkCacheUpdateEventArgs e)
	{
		if (_chunkCacheUpdate != null)
		{
			_chunkCacheUpdate.Invoke(this, e);
		}
	}

	public void SetTokenId(Token token, byte newId)
	{
		token.Id = newId;
		if (token is Chunk)
		{
			(token as Chunk).Style = _properties.SyntaxStyles[newId];
		}
	}

	public Token GetCacheToken(int screenLine)
	{
		_chunkCache.UpdateChunksUpTo(screenLine);
		return _chunkCache.GetToken(screenLine);
	}

	public string ConvertTabularHtmloFormatToExcel(string html)
	{
		if (string.IsNullOrEmpty(html))
		{
			return html;
		}
		try
		{
			HtmlAgilityPack.HtmlDocument htmlDocument = new HtmlAgilityPack.HtmlDocument();
			htmlDocument.LoadHtml(html);
			HtmlNode htmlNode = htmlDocument.DocumentNode.SelectSingleNode("/html/body/table");
			if (htmlNode == null)
			{
				return html;
			}
			HtmlNodeCollection htmlNodeCollection = htmlNode.SelectNodes("tr");
			if (htmlNodeCollection != null)
			{
				StringBuilder stringBuilder = new StringBuilder();
				for (int i = 0; i < htmlNodeCollection.Count; i++)
				{
					stringBuilder.Append((i == 0) ? "" : "\r\n");
					HtmlNodeCollection htmlNodeCollection2 = htmlNodeCollection[i].SelectNodes("td");
					if (htmlNodeCollection2.Count != 7)
					{
						return html;
					}
					int[] array = new int[7] { 0, 1, 2, 3, 4, 6, 5 };
					for (int j = 0; j < htmlNodeCollection2.Count; j++)
					{
						int num = array[j];
						string text = ((num == 0) ? htmlNodeCollection2[num].InnerText : ("\t" + htmlNodeCollection2[num].InnerText));
						if (num == 6 && !string.IsNullOrEmpty(text))
						{
							text = ((!text.EndsWith("\r\n")) ? Strings.PasteDefault : (text.Contains("readwrite") ? Strings.PasteReadWrite : (text.Contains("read") ? Strings.PasteRead : ((!text.Contains("write")) ? Strings.PasteDefault : Strings.PasteWrite))));
							text = "\t" + text;
						}
						stringBuilder.Append(text);
					}
				}
				return stringBuilder.ToString();
			}
		}
		catch (Exception exception)
		{
			Log.Error(exception, "SynEdControl.ConvertTabularHtmloFormatToExcel");
		}
		return html;
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
		this._caretTimer = new System.Windows.Forms.Timer(this.components);
		this._zoomButton = new System.Windows.Forms.Button();
		this._zoomValue = new Inovance.InoPro.InoControls.UnselectableButton();
		this._vertScrollBar = new Inovance.InoPro.InoControls.MyVScrollBar();
		this._horzScrollBar = new Inovance.InoPro.InoControls.MyHScrollBar();
		this._textArea = new Inovance.InoPro.InoControls.TextArea();
		this._margin = new Inovance.InoPro.InoControls.Margin();
		base.SuspendLayout();
		this._caretTimer.Interval = 500;
		this._zoomButton.Anchor = System.Windows.Forms.AnchorStyles.Bottom | System.Windows.Forms.AnchorStyles.Right;
		this._zoomButton.FlatAppearance.BorderColor = System.Drawing.SystemColors.ControlDark;
		this._zoomButton.FlatStyle = System.Windows.Forms.FlatStyle.Flat;
		this._zoomButton.Location = new System.Drawing.Point(460, 323);
		this._zoomButton.Name = "_zoomButton";
		this._zoomButton.Size = new System.Drawing.Size(20, 20);
		this._zoomButton.TabIndex = 4;
		this._zoomButton.UseVisualStyleBackColor = true;
		this._zoomValue.Anchor = System.Windows.Forms.AnchorStyles.Bottom | System.Windows.Forms.AnchorStyles.Right;
		this._zoomValue.FlatAppearance.BorderColor = System.Drawing.SystemColors.ControlDark;
		this._zoomValue.FlatStyle = System.Windows.Forms.FlatStyle.Flat;
		this._zoomValue.Location = new System.Drawing.Point(410, 323);
		this._zoomValue.Name = "_zoomValue";
		this._zoomValue.Size = new System.Drawing.Size(50, 20);
		this._zoomValue.TabIndex = 6;
		this._zoomValue.UseVisualStyleBackColor = true;
		this._vertScrollBar.Location = new System.Drawing.Point(440, 184);
		this._vertScrollBar.Name = "_vertScrollBar";
		this._vertScrollBar.Size = new System.Drawing.Size(17, 80);
		this._vertScrollBar.TabIndex = 3;
		this._horzScrollBar.Location = new System.Drawing.Point(64, 320);
		this._horzScrollBar.Name = "_horzScrollBar";
		this._horzScrollBar.Size = new System.Drawing.Size(80, 17);
		this._horzScrollBar.TabIndex = 2;
		this._textArea.AllowDrop = true;
		this._textArea.BackColor = System.Drawing.SystemColors.Control;
		this._textArea.Cursor = System.Windows.Forms.Cursors.IBeam;
		this._textArea.Font = new System.Drawing.Font("Courier New", 8.25f, System.Drawing.FontStyle.Regular, System.Drawing.GraphicsUnit.Point, 0);
		this._textArea.Location = new System.Drawing.Point(96, 0);
		this._textArea.Name = "_textArea";
		this._textArea.Size = new System.Drawing.Size(336, 280);
		this._textArea.TabIndex = 1;
		this._margin.Font = new System.Drawing.Font("Courier New", 8.25f, System.Drawing.FontStyle.Regular, System.Drawing.GraphicsUnit.Point, 0);
		this._margin.Location = new System.Drawing.Point(0, 0);
		this._margin.Name = "_margin";
		this._margin.Size = new System.Drawing.Size(88, 280);
		this._margin.TabIndex = 0;
		base.Controls.Add(this._zoomValue);
		base.Controls.Add(this._zoomButton);
		base.Controls.Add(this._vertScrollBar);
		base.Controls.Add(this._horzScrollBar);
		base.Controls.Add(this._textArea);
		base.Controls.Add(this._margin);
		base.Name = "SynEdControl";
		base.Size = new System.Drawing.Size(480, 360);
		base.ResumeLayout(false);
	}
}
