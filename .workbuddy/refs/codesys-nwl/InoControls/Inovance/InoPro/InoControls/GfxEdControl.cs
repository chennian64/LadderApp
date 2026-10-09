using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Automation.Provider;
using System.Windows.Forms;
using _3S.CoDeSys.ControlsContrib.CommandBar;
using _3S.CoDeSys.ControlsContrib.Controls;
using _3S.CoDeSys.Utilities;
using _3S.CoDeSys.UtilitiesContrib;

namespace Inovance.InoPro.InoControls;

public class GfxEdControl : UserControl
{
	private bool _bAutoUpdateCanvasSize;

	private bool _bSelectionChangedOccurred;

	private bool _bZoomButtonVisible;

	private GfxCellCollection _cachedSelectedCells;

	private Size _canvasSize;

	private Matrix _canvasToControl;

	private GfxCellCollection _cells;

	private CellSelectionHandler _cellSelectionHandler;

	private Matrix _controlToCanvas;

	private Brush _danglingBrush;

	private GfxCell[] _danglingCells;

	private Point _danglingOffset;

	private Control _dummyControl;

	private WeakMulticastDelegate _ehAdditionalPaint;

	private WeakMulticastDelegate _ehAdditionalPaintBelow;

	private WeakMulticastDelegate _ehCellAdded;

	private WeakMulticastDelegate _ehCellChanged;

	private WeakMulticastDelegate _ehCellRemoved;

	private WeakMulticastDelegate _ehFocusChanged;

	private WeakMulticastDelegate _ehPaintOverlay;

	private WeakMulticastDelegate _ehSelectionChanged;

	private WeakMulticastDelegate _ehZoomFactorChanged;

	private GfxCell _focusedCell;

	private float _fZoomFactor;

	private GfxCell _hoveredCell;

	private long _lastAutoScrollTime;

	private Bitmap _magnifierBitmap;

	private Icon _magnifierIcon;

	private Size _minimumCanvasSize;

	private MouseTool _mouseTool;

	private int _nBeginOmitSelectionChangedEvent;

	private int _nBeginUpdate;

	private NeighborCellHandler _neighborCellHandler;

	private Icon _panningIcon;

	private PanningInfo _panningInfo;

	private Icon _pointerIcon;

	private Point _ptOldAutoScrollPosition;

	private Point _ptRubberbandLineEnd;

	private Point _ptRubberbandLineStart;

	private Point _ptRubberbandRectEnd;

	private Point _ptRubberbandRectStart;

	private Point _ptSelRectEnd;

	private Point _ptSelRectStart;

	private Pen _rubberbandRectPen;

	private LHashSet<GfxCell> _selectedCells;

	private GfxEdControlUiaProvider _uiaProvider;

	private CommandBarContextMenu _zoomContextMenu;

	private Icon _zoomIcon;

	private int _zoomValueWidth;

	private readonly Dictionary<string, float> DefaultZoomValues;

	private static GfxCellBoundsList s_cellBoundsList = new GfxCellBoundsList();

	public bool AutoUpdateCanvasSize
	{
		get
		{
			return _bAutoUpdateCanvasSize;
		}
		set
		{
			_bAutoUpdateCanvasSize = value;
		}
	}

	public Size CanvasSize
	{
		get
		{
			return _canvasSize;
		}
		set
		{
			_canvasSize = new Size((int)Math.Ceiling((float)value.Width * _fZoomFactor), (int)Math.Ceiling((float)value.Height * _fZoomFactor));
			_canvasSize.Width = Math.Max(_canvasSize.Width, _minimumCanvasSize.Width);
			_canvasSize.Height = Math.Max(_canvasSize.Height, _minimumCanvasSize.Height);
			base.AutoScrollMinSize = _canvasSize;
		}
	}

	public GfxCellCollection Cells => _cells;

	public CellSelectionHandler CellSelectionHandler
	{
		get
		{
			return _cellSelectionHandler;
		}
		set
		{
			_cellSelectionHandler = value;
		}
	}

	public Point CenterPoint
	{
		get
		{
			Rectangle clientRectangle = base.ClientRectangle;
			Rectangle rectangle = RectangleToCanvas(clientRectangle);
			return new Point(rectangle.X + rectangle.Width / 2, rectangle.Y + rectangle.Height / 2);
		}
		set
		{
			Point point = PointToControl(value);
			Rectangle rectControl = new Rectangle(point.X - base.ClientRectangle.Width / 2, point.Y - base.ClientRectangle.Height / 2, base.ClientRectangle.Width, base.ClientRectangle.Height);
			Rectangle rectCanvas = RectangleToCanvas(rectControl);
			EnsureVisible(rectCanvas, useMargin: false);
		}
	}

	public DanglingCellsArea DanglingCellsArea { get; set; }

	public GfxCell FocusedCell
	{
		get
		{
			return _focusedCell;
		}
		set
		{
			if (value == _focusedCell)
			{
				return;
			}
			if (_focusedCell != null)
			{
				_focusedCell.RaiseLostFocus(EventArgs.Empty);
				for (GfxCell focusedCell = _focusedCell; focusedCell != null; focusedCell = focusedCell.Parent)
				{
					focusedCell.RaiseLeave(EventArgs.Empty);
				}
			}
			_focusedCell = value;
			if (_focusedCell != null)
			{
				for (GfxCell focusedCell2 = _focusedCell; focusedCell2 != null; focusedCell2 = focusedCell2.Parent)
				{
					focusedCell2.RaiseEnter(EventArgs.Empty);
				}
				_focusedCell.RaiseGotFocus(EventArgs.Empty);
			}
			OnFocusChanged(EventArgs.Empty);
		}
	}

	public bool HasCells => _cells.Count > 0;

	public GfxCell HoveredCell => _hoveredCell;

	private Rectangle MagnifierButtonBounds
	{
		get
		{
			Rectangle zoomValueBounds = ZoomValueBounds;
			Rectangle zoomButtonBounds = ZoomButtonBounds;
			return new Rectangle(zoomValueBounds.X - 2 * zoomButtonBounds.Width, zoomValueBounds.Y, zoomButtonBounds.Width, zoomButtonBounds.Height);
		}
	}

	private Rectangle MagnifierWindowBounds
	{
		get
		{
			Rectangle zoomButtonBounds = ZoomButtonBounds;
			return new Rectangle(zoomButtonBounds.Right - 320, zoomButtonBounds.Top - 320, 320, 320);
		}
	}

	public Size MinimumCanvasSize
	{
		get
		{
			return _minimumCanvasSize;
		}
		set
		{
			_minimumCanvasSize = value;
			CanvasSize = CanvasSize;
		}
	}

	public MouseTool MouseTool
	{
		get
		{
			return _mouseTool;
		}
		set
		{
			if (value != _mouseTool)
			{
				_mouseTool = value;
				switch (_mouseTool)
				{
				case MouseTool.Panning:
					Cursor = Cursors.SizeAll;
					break;
				case MouseTool.Magnifier:
					Cursor = Cursors.Cross;
					break;
				default:
					Cursor = Cursors.Arrow;
					break;
				}
				if (_magnifierBitmap != null)
				{
					_magnifierBitmap.Dispose();
					_magnifierBitmap = null;
				}
				Invalidate();
			}
		}
	}

	public NeighborCellHandler NeighborCellHandler
	{
		get
		{
			return _neighborCellHandler;
		}
		set
		{
			_neighborCellHandler = value;
		}
	}

	private Rectangle PanningButtonBounds
	{
		get
		{
			Rectangle magnifierButtonBounds = MagnifierButtonBounds;
			Rectangle zoomButtonBounds = ZoomButtonBounds;
			return new Rectangle(magnifierButtonBounds.X - zoomButtonBounds.Width, magnifierButtonBounds.Y, zoomButtonBounds.Width, zoomButtonBounds.Height);
		}
	}

	private Rectangle PointerButtonBounds
	{
		get
		{
			Rectangle panningButtonBounds = PanningButtonBounds;
			Rectangle zoomButtonBounds = ZoomButtonBounds;
			return new Rectangle(panningButtonBounds.X - zoomButtonBounds.Width, panningButtonBounds.Y, zoomButtonBounds.Width, zoomButtonBounds.Height);
		}
	}

	private GfxEdControlUiaProvider Provider
	{
		get
		{
			if (_uiaProvider == null)
			{
				_uiaProvider = new GfxEdControlUiaProvider(this);
			}
			return _uiaProvider;
		}
	}

	public GfxCellCollection SelectedCells
	{
		get
		{
			if (_cachedSelectedCells == null)
			{
				_cachedSelectedCells = new GfxCellCollection(_selectedCells);
			}
			return _cachedSelectedCells;
		}
	}

	private static bool ShiftOrCtrl
	{
		get
		{
			if ((Control.ModifierKeys & Keys.Shift) == 0)
			{
				return (Control.ModifierKeys & Keys.Control) != 0;
			}
			return true;
		}
	}

	private Rectangle ZoomButtonBounds
	{
		get
		{
			Rectangle result = new Rectangle(base.Width - 20, base.Height - 20, 20, 20);
			if (base.HScroll)
			{
				result.Offset(0, -SystemInformation.HorizontalScrollBarHeight);
			}
			if (base.VScroll)
			{
				result.Offset(-SystemInformation.VerticalScrollBarWidth, 0);
			}
			return result;
		}
	}

	public bool ZoomButtonVisible
	{
		get
		{
			return _bZoomButtonVisible;
		}
		set
		{
			_bZoomButtonVisible = value;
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
				Point centerPoint = CenterPoint;
				_fZoomFactor = value;
				UpdateMatrices(out var _);
				UpdateAutoScroll();
				CenterPoint = centerPoint;
				Refresh();
				OnZoomFactorChanged(EventArgs.Empty);
			}
			float? num = null;
			num = (float)Math.Round(_fZoomFactor, 2);
			_zoomContextMenu.Items.Clear();
			bool flag = false;
			foreach (KeyValuePair<string, float> defaultZoomValue in DefaultZoomValues)
			{
				if (num.HasValue)
				{
					float? num2 = num;
					float value2 = defaultZoomValue.Value;
					if (num2.GetValueOrDefault() > value2 && num2.HasValue && !flag)
					{
						int num3 = (int)Math.Round(ZoomFactor * 100f);
						CommandBarCheckBox commandBarCheckBox = _zoomContextMenu.Items.AddCheckBox($"{num3:d}%");
						commandBarCheckBox.IsChecked = true;
						commandBarCheckBox.Click += OnCustomZoomClick;
						flag = true;
					}
				}
				CommandBarCheckBox commandBarCheckBox2 = _zoomContextMenu.Items.AddCheckBox(defaultZoomValue.Key);
				commandBarCheckBox2.Click += OnDefaultZoomClick;
				if (!num.HasValue)
				{
					int num4 = (int)Math.Round(ZoomFactor * 100f);
					string text = $"{num4:d}%";
					if (commandBarCheckBox2.Text == text)
					{
						commandBarCheckBox2.IsChecked = true;
					}
				}
				if (num.HasValue)
				{
					float? num2 = num;
					float value2 = defaultZoomValue.Value;
					if (num2.GetValueOrDefault() == value2 && num2.HasValue && !flag)
					{
						flag = true;
						commandBarCheckBox2.IsChecked = true;
					}
				}
			}
			if (num.HasValue && !flag)
			{
				int num5 = (int)Math.Round(ZoomFactor * 100f);
				_zoomContextMenu.Items.AddCheckBox($"{num5:d}%").IsChecked = true;
			}
			_zoomContextMenu.Items.AddSeparator();
			_zoomContextMenu.Items.AddButton("...", OnZoomArbitrary);
		}
	}

	public bool DisableVerticalAutoScroll { get; set; }

	private Rectangle ZoomValueBounds
	{
		get
		{
			if (_zoomValueWidth < 0)
			{
				using (CreateGraphics())
				{
					_zoomValueWidth = System.Windows.Forms.TextRenderer.MeasureText("1000 %", Font).Width;
				}
			}
			return new Rectangle(ZoomButtonBounds.Left - _zoomValueWidth, ZoomButtonBounds.Top, _zoomValueWidth, ZoomButtonBounds.Height);
		}
	}

	public event PaintEventHandler AdditionalPaint
	{
		add
		{
			_ehAdditionalPaint = WeakMulticastDelegate.CombineUnique(_ehAdditionalPaint, value);
		}
		remove
		{
			_ehAdditionalPaint = WeakMulticastDelegate.Remove(_ehAdditionalPaint, value);
		}
	}

	public event PaintEventHandler AdditionalPaintBelow
	{
		add
		{
			_ehAdditionalPaintBelow = WeakMulticastDelegate.CombineUnique(_ehAdditionalPaintBelow, value);
		}
		remove
		{
			_ehAdditionalPaintBelow = WeakMulticastDelegate.Remove(_ehAdditionalPaintBelow, value);
		}
	}

	public event GfxCellEventHandler CellAdded
	{
		add
		{
			_ehCellAdded = WeakMulticastDelegate.CombineUnique(_ehCellAdded, value);
		}
		remove
		{
			_ehCellAdded = WeakMulticastDelegate.Remove(_ehCellAdded, value);
		}
	}

	public event GfxCellEventHandler CellChanged
	{
		add
		{
			_ehCellChanged = WeakMulticastDelegate.CombineUnique(_ehCellChanged, value);
		}
		remove
		{
			_ehCellChanged = WeakMulticastDelegate.Remove(_ehCellChanged, value);
		}
	}

	public event GfxCellEventHandler CellRemoved
	{
		add
		{
			_ehCellRemoved = WeakMulticastDelegate.CombineUnique(_ehCellRemoved, value);
		}
		remove
		{
			_ehCellRemoved = WeakMulticastDelegate.Remove(_ehCellRemoved, value);
		}
	}

	public event EventHandler FocusChanged
	{
		add
		{
			_ehFocusChanged = WeakMulticastDelegate.CombineUnique(_ehFocusChanged, value);
		}
		remove
		{
			_ehFocusChanged = WeakMulticastDelegate.Remove(_ehFocusChanged, value);
		}
	}

	public event PaintEventHandler PaintOverlay
	{
		add
		{
			_ehPaintOverlay = WeakMulticastDelegate.CombineUnique(_ehPaintOverlay, value);
		}
		remove
		{
			_ehPaintOverlay = WeakMulticastDelegate.Remove(_ehPaintOverlay, value);
		}
	}

	public event EventHandler SelectionChanged
	{
		add
		{
			_ehSelectionChanged = WeakMulticastDelegate.CombineUnique(_ehSelectionChanged, value);
		}
		remove
		{
			_ehSelectionChanged = WeakMulticastDelegate.Remove(_ehSelectionChanged, value);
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

	public GfxEdControl()
	{
		DefaultZoomValues = new Dictionary<string, float>();
		_selectedCells = new LHashSet<GfxCell>();
		_bZoomButtonVisible = true;
		_fZoomFactor = 1f;
		_controlToCanvas = new Matrix();
		_canvasToControl = new Matrix();
		_zoomValueWidth = -1;
		_zoomContextMenu = new CommandBarContextMenu();
		_danglingBrush = new SolidBrush(Color.FromArgb(128, Color.Gray));
		_bAutoUpdateCanvasSize = true;
		InitializeComponent();
		SetStyle(ControlStyles.AllPaintingInWmPaint, value: true);
		SetStyle(ControlStyles.OptimizedDoubleBuffer, value: true);
		SetStyle(ControlStyles.UserPaint, value: true);
		_cells = new GfxCellCollection(this);
		_zoomIcon = ResourceHelper.LoadIcon(typeof(WizardControl), "_3S.CoDeSys.ControlsContrib.Resources.Zoom.ico");
		_pointerIcon = ResourceHelper.LoadIcon(typeof(WizardControl), "_3S.CoDeSys.ControlsContrib.Resources.Pointer.ico");
		_panningIcon = ResourceHelper.LoadIcon(typeof(WizardControl), "_3S.CoDeSys.ControlsContrib.Resources.Panning.ico");
		_magnifierIcon = ResourceHelper.LoadIcon(typeof(WizardControl), "_3S.CoDeSys.ControlsContrib.Resources.Magnifier.ico");
		DefaultZoomValues.Add("400%", 4f);
		DefaultZoomValues.Add("200%", 2f);
		DefaultZoomValues.Add("150%", 1.5f);
		DefaultZoomValues.Add("100%", 1f);
		DefaultZoomValues.Add("50%", 0.5f);
		DefaultZoomValues.Add("25%", 0.25f);
		ZoomFactor = _fZoomFactor;
		UpdateMatrices(out var _);
		UpdateAutoScroll();
		_rubberbandRectPen = new Pen(Color.Black);
		_rubberbandRectPen.DashStyle = DashStyle.Dot;
		_dummyControl = new Control(this, "__dummycontrol__");
		_dummyControl.Visible = false;
	}

	private void AttachCell(GfxCell cell)
	{
		cell.CellAdded += OnSubCellAdded;
		cell.CellRemoved += OnSubCellRemoved;
		foreach (GfxCell cell2 in cell.Cells)
		{
			AttachCell(cell2);
		}
	}

	public void BeginOmitSelectionChangedEvent()
	{
		_nBeginOmitSelectionChangedEvent++;
	}

	public void BeginUpdate()
	{
		_nBeginUpdate++;
	}

	public bool Contains(GfxCell cell, bool bRecursive)
	{
		if (_cells.Contains(cell))
		{
			return true;
		}
		if (bRecursive)
		{
			foreach (GfxCell cell2 in _cells)
			{
				if (cell2.Contains(cell, bRecursive: true))
				{
					return true;
				}
			}
		}
		return false;
	}

	public void DeselectAll()
	{
		try
		{
			BeginUpdate();
			BeginOmitSelectionChangedEvent();
			foreach (GfxCell selectedCell in SelectedCells)
			{
				SelectCell(selectedCell, bSelect: false);
			}
		}
		finally
		{
			EndOmitSelectionChangedEvent();
			EndUpdate();
		}
	}

	private void DeselectAllBut(GfxCell exceptionCell)
	{
		try
		{
			BeginUpdate();
			BeginOmitSelectionChangedEvent();
			foreach (GfxCell selectedCell in SelectedCells)
			{
				if (selectedCell != exceptionCell)
				{
					SelectCell(selectedCell, bSelect: false);
				}
			}
		}
		finally
		{
			EndOmitSelectionChangedEvent();
			EndUpdate();
		}
	}

	private void DetachCell(GfxCell cell)
	{
		SelectCell(cell, bSelect: false);
		if (FocusedCell == cell)
		{
			FocusedCell = null;
		}
		cell.CellAdded -= OnSubCellAdded;
		cell.CellRemoved -= OnSubCellRemoved;
		foreach (GfxCell cell2 in cell.Cells)
		{
			DetachCell(cell2);
		}
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing)
		{
			_zoomIcon.Dispose();
			_pointerIcon.Dispose();
			_panningIcon.Dispose();
			_magnifierIcon.Dispose();
			_rubberbandRectPen.Dispose();
			if (_magnifierBitmap != null)
			{
				_magnifierBitmap.Dispose();
				_magnifierBitmap = null;
			}
			Cells.Clear();
		}
		base.Dispose(disposing);
	}

	public void DrawRubberbandLine(Point ptStart, Point ptEnd)
	{
		_ptRubberbandLineStart = ptStart;
		_ptRubberbandLineEnd = ptEnd;
		Refresh();
	}

	public void DrawRubberbandRect(Point ptStart, Point ptEnd)
	{
		_ptRubberbandRectStart = ptStart;
		_ptRubberbandRectEnd = ptEnd;
		Refresh();
	}

	public void EndOmitSelectionChangedEvent()
	{
		_nBeginOmitSelectionChangedEvent = Math.Max(0, _nBeginOmitSelectionChangedEvent - 1);
		if (_nBeginOmitSelectionChangedEvent == 0 && _bSelectionChangedOccurred)
		{
			OnSelectionChanged(EventArgs.Empty);
		}
	}

	public void EndUpdate()
	{
		_nBeginUpdate = Math.Max(0, _nBeginUpdate - 1);
		if (_nBeginUpdate == 0)
		{
			Refresh();
		}
	}

	public void EnsureVisible(GfxCell cell)
	{
		if (cell == null)
		{
			throw new ArgumentNullException("cell");
		}
		EnsureVisible(cell.AbsoluteBounds);
	}

	public void EnsureVisible(GfxCell[] cells)
	{
		if (cells == null)
		{
			throw new ArgumentNullException("cells");
		}
		Rectangle rectangle = Rectangle.Empty;
		foreach (GfxCell gfxCell in cells)
		{
			rectangle = ((!(rectangle == Rectangle.Empty)) ? Rectangle.Union(rectangle, gfxCell.AbsoluteBounds) : gfxCell.AbsoluteBounds);
		}
		EnsureVisible(rectangle);
	}

	public void EnsureVisible(Rectangle rectCanvas)
	{
		EnsureVisible(rectCanvas, useMargin: true);
	}

	internal void EnsureVisible(Rectangle rectCanvas, bool useMargin)
	{
		Rectangle rectangle = RectangleToControl(rectCanvas);
		Rectangle bounds = ((!useMargin) ? rectangle : new Rectangle(rectangle.X - 16, rectangle.Y - 16, rectangle.Width + 32, rectangle.Height + 32));
		_dummyControl.Bounds = bounds;
		ScrollControlIntoView(_dummyControl);
	}

	public void EraseRubberbandLine()
	{
		_ptRubberbandLineStart = Point.Empty;
		_ptRubberbandLineEnd = Point.Empty;
		Refresh();
	}

	public void EraseRubberbandRect()
	{
		_ptRubberbandRectStart = Point.Empty;
		_ptRubberbandRectEnd = Point.Empty;
		Refresh();
	}

	private void FillCellBoundsList(GfxCellBoundsList cellBoundsList)
	{
		cellBoundsList.Clear();
		FillCellBoundsList(_cells, cellBoundsList);
	}

	private static void FillCellBoundsList(GfxCellCollection coll, GfxCellBoundsList cellBoundsList)
	{
		foreach (GfxCell item in coll)
		{
			if (item.UserCanSelect && item.Visible)
			{
				cellBoundsList.Add(item);
			}
			FillCellBoundsList(item.Cells, cellBoundsList);
		}
	}

	public GfxCellCollection GetAllCellsAt(Point pointCanvas)
	{
		LList<GfxCell> lList = new LList<GfxCell>();
		GetAllCellsAt(_cells, lList, pointCanvas);
		return new GfxCellCollection(lList);
	}

	private void GetAllCellsAt(GfxCellCollection coll, LList<GfxCell> list, Point pointCanvas)
	{
		for (int num = coll.Count - 1; num >= 0; num--)
		{
			GfxCell gfxCell = coll[num];
			if (gfxCell.AbsoluteBounds.Contains(pointCanvas) && gfxCell.Visible)
			{
				GetAllCellsAt(gfxCell.Cells, list, pointCanvas);
				list.Add(gfxCell);
			}
		}
	}

	public GfxCell GetCellAt(Point pointCanvas)
	{
		return GetCellAt(_cells, pointCanvas);
	}

	private static GfxCell GetCellAt(GfxCellCollection coll, Point pointCanvas)
	{
		for (int num = coll.Count - 1; num >= 0; num--)
		{
			GfxCell gfxCell = coll[num];
			GfxCell cellAt = GetCellAt(gfxCell.Cells, pointCanvas);
			if (cellAt != null)
			{
				return cellAt;
			}
			if (gfxCell.AbsoluteBounds.Contains(pointCanvas) && gfxCell.Visible)
			{
				return gfxCell;
			}
		}
		return null;
	}

	public GfxCell GetSelectableBottomNeighborCell(GfxCell cell)
	{
		return GetSelectableBottomNeighborCell(cell, bAlternative: false);
	}

	public GfxCell GetSelectableBottomNeighborCell(GfxCell cell, bool bAlternative)
	{
		GfxCell gfxCell = null;
		if (_neighborCellHandler != null)
		{
			gfxCell = _neighborCellHandler(cell, GfxDirection.Down, bAlternative);
		}
		if (gfxCell == null)
		{
			FillCellBoundsList(s_cellBoundsList);
			gfxCell = s_cellBoundsList.FindBottom(cell);
		}
		return gfxCell;
	}

	public GfxCell GetSelectableLeftNeighborCell(GfxCell cell)
	{
		return GetSelectableLeftNeighborCell(cell, bAlternative: false);
	}

	public GfxCell GetSelectableLeftNeighborCell(GfxCell cell, bool bAlternative)
	{
		GfxCell gfxCell = null;
		if (_neighborCellHandler != null)
		{
			gfxCell = _neighborCellHandler(cell, GfxDirection.Left, bAlternative);
		}
		if (gfxCell == null)
		{
			FillCellBoundsList(s_cellBoundsList);
			gfxCell = s_cellBoundsList.FindLeft(cell);
		}
		return gfxCell;
	}

	public GfxCell GetSelectableRightNeighborCell(GfxCell cell)
	{
		return GetSelectableRightNeighborCell(cell, bAlternative: false);
	}

	public GfxCell GetSelectableRightNeighborCell(GfxCell cell, bool bAlternative)
	{
		GfxCell gfxCell = null;
		if (_neighborCellHandler != null)
		{
			gfxCell = _neighborCellHandler(cell, GfxDirection.Right, bAlternative);
		}
		if (gfxCell == null)
		{
			FillCellBoundsList(s_cellBoundsList);
			gfxCell = s_cellBoundsList.FindRight(cell);
		}
		return gfxCell;
	}

	public GfxCell GetSelectableTopNeighborCell(GfxCell cell)
	{
		return GetSelectableTopNeighborCell(cell, bAlternative: false);
	}

	public GfxCell GetSelectableTopNeighborCell(GfxCell cell, bool bAlternative)
	{
		GfxCell gfxCell = null;
		if (_neighborCellHandler != null)
		{
			gfxCell = _neighborCellHandler(cell, GfxDirection.Up, bAlternative);
		}
		if (gfxCell == null)
		{
			FillCellBoundsList(s_cellBoundsList);
			gfxCell = s_cellBoundsList.FindTop(cell);
		}
		return gfxCell;
	}

	public GfxCellCollection GetTopLevelCellsIn(Rectangle rectCanvas)
	{
		LList<GfxCell> lList = new LList<GfxCell>();
		foreach (GfxCell cell in _cells)
		{
			Rectangle absoluteBounds = cell.AbsoluteBounds;
			if (rectCanvas.Contains(absoluteBounds) && cell.Visible)
			{
				lList.Add(cell);
			}
		}
		return new GfxCellCollection(lList);
	}

	public GfxCellCollection GetTopLevelPaintCellsIn(Rectangle rectCanvas)
	{
		LList<GfxCell> lList = new LList<GfxCell>();
		foreach (GfxCell cell in _cells)
		{
			Point location = cell.AbsoluteBounds.Location;
			Rectangle displayRectangle = cell.DisplayRectangle;
			int num = Math.Min(displayRectangle.Left, 0);
			int num2 = Math.Min(displayRectangle.Top, 0);
			location.X += num;
			location.Y += num2;
			Size size = new Size(Math.Max(cell.AbsoluteBounds.Width - num, displayRectangle.Width), Math.Max(cell.AbsoluteBounds.Height - num2, displayRectangle.Height));
			Rectangle rect = new Rectangle(location, size);
			if (rectCanvas.IntersectsWith(rect) && cell.Visible)
			{
				lList.Add(cell);
			}
		}
		return new GfxCellCollection(lList);
	}

	private static ZoomDirection GetZoomDirection(MouseEventArgs e)
	{
		if (Math.Sign(e.Delta) < 0)
		{
			return ZoomDirection.Down;
		}
		if (Math.Sign(e.Delta) > 0)
		{
			return ZoomDirection.Up;
		}
		return ZoomDirection.None;
	}

	private void InitializeComponent()
	{
		base.SuspendLayout();
		this.AllowDrop = true;
		this.AutoScroll = true;
		this.BackColor = System.Drawing.SystemColors.Window;
		this.Font = new System.Drawing.Font("Tahoma", 8.25f, System.Drawing.FontStyle.Regular, System.Drawing.GraphicsUnit.Point, 0);
		base.Name = "GfxEdControl";
		base.Size = new System.Drawing.Size(480, 400);
		base.ResumeLayout(false);
	}

	private void InitZoomContextMenu(float? customZoomFactor)
	{
		float? num = null;
		if (customZoomFactor.HasValue)
		{
			num = (float)Math.Round(customZoomFactor.Value, 2);
		}
		_zoomContextMenu.Items.Clear();
		bool flag = false;
		foreach (KeyValuePair<string, float> defaultZoomValue in DefaultZoomValues)
		{
			if (num.HasValue)
			{
				float? num2 = num;
				float value = defaultZoomValue.Value;
				if (num2.GetValueOrDefault() > value && num2.HasValue && !flag)
				{
					int num3 = (int)Math.Round(ZoomFactor * 100f);
					CommandBarCheckBox commandBarCheckBox = _zoomContextMenu.Items.AddCheckBox($"{num3:d}%");
					commandBarCheckBox.IsChecked = true;
					commandBarCheckBox.Click += OnCustomZoomClick;
					flag = true;
				}
			}
			CommandBarCheckBox commandBarCheckBox2 = _zoomContextMenu.Items.AddCheckBox(defaultZoomValue.Key);
			commandBarCheckBox2.Click += OnDefaultZoomClick;
			if (!num.HasValue)
			{
				int num4 = (int)Math.Round(ZoomFactor * 100f);
				string text = $"{num4:d}%";
				if (commandBarCheckBox2.Text == text)
				{
					commandBarCheckBox2.IsChecked = true;
				}
			}
			if (num.HasValue)
			{
				float? num2 = num;
				float value = defaultZoomValue.Value;
				if (num2.GetValueOrDefault() == value && num2.HasValue && !flag)
				{
					flag = true;
					commandBarCheckBox2.IsChecked = true;
				}
			}
		}
		if (num.HasValue && !flag)
		{
			int num5 = (int)Math.Round(ZoomFactor * 100f);
			_zoomContextMenu.Items.AddCheckBox($"{num5:d}%").IsChecked = true;
		}
		_zoomContextMenu.Items.AddSeparator();
		_zoomContextMenu.Items.AddButton("...", OnZoomArbitrary);
	}

	public void InvalidateCell(GfxCell cell)
	{
		if (cell == null)
		{
			throw new ArgumentNullException("cell");
		}
		if (_nBeginUpdate == 0)
		{
			Rectangle rectCanvas = RectangleToCanvas(cell, cell.DisplayRectangle);
			rectCanvas.Inflate(2, 2);
			Rectangle rc = RectangleToControl(rectCanvas);
			Invalidate(rc);
		}
	}

	public bool IsCellSelected(GfxCell cell)
	{
		return _selectedCells.Contains(cell);
	}

	protected override bool IsInputChar(char c)
	{
		return true;
	}

	protected override bool IsInputKey(Keys keyData)
	{
		return true;
	}

	protected void MaybePerformAutoScroll(Point mousePosition)
	{
		if (DisableVerticalAutoScroll || DateTime.Now.Ticks - _lastAutoScrollTime < 500000)
		{
			return;
		}
		int num = 0;
		int num2 = 0;
		if (mousePosition.X < 0)
		{
			num = mousePosition.X;
		}
		else if (mousePosition.X > base.Width)
		{
			num = mousePosition.X - base.Width;
		}
		if (mousePosition.Y < 0)
		{
			num2 = mousePosition.Y;
		}
		else if (mousePosition.Y > base.Height)
		{
			num2 = mousePosition.Y - base.Height;
		}
		if (num != 0 || num2 != 0)
		{
			int num3 = -base.AutoScrollPosition.X + num;
			int num4 = -base.AutoScrollPosition.Y + num2;
			if (_danglingOffset != Point.Empty)
			{
				_danglingOffset.X += num;
				_danglingOffset.Y += num2;
			}
			UpdateAutoScroll();
			base.AutoScrollPosition = new Point(num3, num4);
			_lastAutoScrollTime = DateTime.Now.Ticks;
		}
	}

	protected virtual void OnAdditionalPaint(PaintEventArgs e)
	{
		if (_ehAdditionalPaint != null)
		{
			object[] args = new object[2] { this, e };
			_ehAdditionalPaint.Invoke(args);
		}
	}

	protected virtual void OnAdditionalPaintBelow(PaintEventArgs e)
	{
		if (_ehAdditionalPaintBelow != null)
		{
			object[] args = new object[2] { this, e };
			_ehAdditionalPaintBelow.Invoke(args);
		}
	}

	protected virtual void OnCellAdded(GfxCellEventArgs e)
	{
		if (_ehCellAdded != null)
		{
			object[] args = new object[2] { this, e };
			_ehCellAdded.Invoke(args);
		}
	}

	protected virtual void OnCellChanged(GfxCellEventArgs e)
	{
		if (_ehCellChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehCellChanged.Invoke(args);
		}
	}

	protected virtual void OnCellRemoved(GfxCellEventArgs e)
	{
		if (_ehCellRemoved != null)
		{
			object[] args = new object[2] { this, e };
			_ehCellRemoved.Invoke(args);
		}
	}

	protected override void OnClick(EventArgs e)
	{
		base.OnClick(e);
		Point point = PointToClient(Control.MousePosition);
		if (ZoomButtonBounds.Contains(point))
		{
			_zoomContextMenu.Show(this, point);
			return;
		}
		if (PointerButtonBounds.Contains(point))
		{
			MouseTool = MouseTool.Pointer;
			return;
		}
		if (PanningButtonBounds.Contains(point))
		{
			MouseTool = MouseTool.Panning;
			return;
		}
		if (MagnifierButtonBounds.Contains(point))
		{
			MouseTool = MouseTool.Magnifier;
			return;
		}
		Point pointCanvas = PointToCanvas(point);
		GetCellAt(pointCanvas)?.RaiseClick(e);
	}

	protected override void OnControlAdded(ControlEventArgs e)
	{
		base.OnControlAdded(e);
		base.AutoScrollPosition = new Point(-_ptOldAutoScrollPosition.X, -_ptOldAutoScrollPosition.Y);
	}

	protected override void OnControlRemoved(ControlEventArgs e)
	{
		base.OnControlRemoved(e);
		base.AutoScrollPosition = new Point(-_ptOldAutoScrollPosition.X, -_ptOldAutoScrollPosition.Y);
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

	protected override void OnDoubleClick(EventArgs e)
	{
		base.OnDoubleClick(e);
		Point pointControl = PointToClient(Control.MousePosition);
		Point pointCanvas = PointToCanvas(pointControl);
		GetCellAt(pointCanvas)?.RaiseDoubleClick(e);
	}

	protected virtual void OnFocusChanged(EventArgs e)
	{
		if (_ehFocusChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehFocusChanged.Invoke(args);
		}
	}

	protected override void OnKeyDown(KeyEventArgs e)
	{
		base.OnKeyDown(e);
		if (FocusedCell != null)
		{
			FocusedCell.RaiseKeyDown(e);
		}
	}

	protected override void OnKeyPress(KeyPressEventArgs e)
	{
		base.OnKeyPress(e);
		if (FocusedCell != null)
		{
			FocusedCell.RaiseKeyPress(e);
		}
	}

	protected override void OnKeyUp(KeyEventArgs e)
	{
		base.OnKeyUp(e);
		if (FocusedCell != null)
		{
			FocusedCell.RaiseKeyUp(e);
		}
	}

	protected override void OnMouseDown(MouseEventArgs e)
	{
		if (_mouseTool == MouseTool.Panning)
		{
			_panningInfo = new PanningInfo(e.Location, base.AutoScrollPosition);
			base.Capture = true;
			return;
		}
		if (_mouseTool == MouseTool.Magnifier)
		{
			if (!ZoomButtonBounds.Contains(e.Location) && !ZoomValueBounds.Contains(e.Location) && !MagnifierButtonBounds.Contains(e.Location) && !PanningButtonBounds.Contains(e.Location) && !PointerButtonBounds.Contains(e.Location))
			{
				Point centerPoint = PointToCanvas(e.Location);
				ZoomFactor = 1f;
				CenterPoint = centerPoint;
				MouseTool = MouseTool.Pointer;
			}
			return;
		}
		try
		{
			Point point = PointToCanvas(new Point(e.X, e.Y));
			GfxCell cellAt = GetCellAt(point);
			bool bShift = (Control.ModifierKeys & Keys.Shift) > Keys.None;
			bool bCtrl = (Control.ModifierKeys & Keys.Control) > Keys.None;
			if (_cellSelectionHandler == null || !_cellSelectionHandler(FocusedCell, cellAt, bShift, bCtrl, GfxSelectionEvent.MouseDown))
			{
				bool flag = false;
				GfxCell focusedCell = null;
				if (!ShiftOrCtrl && (cellAt == null || !cellAt.Selected))
				{
					DeselectAll();
					flag = true;
					focusedCell = null;
				}
				if (cellAt != null)
				{
					Point point2 = PointToCell(cellAt, point);
					MouseEventArgs e2 = new MouseEventArgs(e.Button, e.Clicks, point2.X, point2.Y, e.Delta);
					cellAt.RaiseMouseDown(e2);
					if (cellAt.UserCanSelect)
					{
						if (!ShiftOrCtrl)
						{
							SelectCell(cellAt, bSelect: true);
						}
						else
						{
							SelectCell(cellAt, !cellAt.Selected);
						}
						flag = true;
						focusedCell = cellAt;
					}
				}
				if (flag)
				{
					FocusedCell = focusedCell;
				}
			}
			else if (cellAt != null)
			{
				Point point3 = PointToCell(cellAt, point);
				MouseEventArgs e3 = new MouseEventArgs(e.Button, e.Clicks, point3.X, point3.Y, e.Delta);
				cellAt.RaiseMouseDown(e3);
			}
			if (cellAt == null && e.Button == MouseButtons.Left)
			{
				_ptSelRectStart = point;
				_ptSelRectEnd = point;
			}
			if (e.Button == MouseButtons.Left)
			{
				base.Capture = true;
			}
		}
		finally
		{
			base.OnMouseDown(e);
		}
	}

	protected override void OnMouseMove(MouseEventArgs e)
	{
		if (_mouseTool == MouseTool.Panning)
		{
			if (ZoomButtonBounds.Contains(e.Location) || ZoomValueBounds.Contains(e.Location) || MagnifierButtonBounds.Contains(e.Location) || PanningButtonBounds.Contains(e.Location) || PointerButtonBounds.Contains(e.Location))
			{
				Cursor = Cursors.Arrow;
			}
			else
			{
				Cursor = Cursors.SizeAll;
			}
			if (e.Button == MouseButtons.Left && _panningInfo != null)
			{
				int num = e.X - _panningInfo.StartClickPoint.X;
				int num2 = e.Y - _panningInfo.StartClickPoint.Y;
				base.AutoScrollPosition = new Point(-_panningInfo.StartAutoScrollPosition.X - num, -_panningInfo.StartAutoScrollPosition.Y - num2);
				OnScroll(EventArgs.Empty as ScrollEventArgs);
			}
			return;
		}
		if (_mouseTool == MouseTool.Magnifier)
		{
			if (ZoomButtonBounds.Contains(e.Location) || ZoomValueBounds.Contains(e.Location) || MagnifierButtonBounds.Contains(e.Location) || PanningButtonBounds.Contains(e.Location) || PointerButtonBounds.Contains(e.Location))
			{
				Cursor = Cursors.Arrow;
				return;
			}
			Cursor = Cursors.Cross;
			Invalidate();
			return;
		}
		base.OnMouseMove(e);
		Point point = PointToCanvas(new Point(e.X, e.Y));
		GfxCell cellAt = GetCellAt(point);
		if (cellAt != null)
		{
			Point point2 = PointToCell(cellAt, point);
			MouseEventArgs e2 = new MouseEventArgs(e.Button, e.Clicks, point2.X, point2.Y, e.Delta);
			cellAt.RaiseMouseMove(e2);
		}
		if (cellAt != _hoveredCell)
		{
			GfxCell hoveredCell = _hoveredCell;
			_hoveredCell = cellAt;
			hoveredCell?.RaiseMouseLeave(EventArgs.Empty);
			if (_hoveredCell != null)
			{
				_hoveredCell.RaiseMouseEnter(EventArgs.Empty);
			}
		}
		if (cellAt != null)
		{
			Cursor = (Cursor)cellAt.Attributes[StandardCellAttributes.CURSOR];
		}
		if (_ptSelRectStart != Point.Empty)
		{
			if (e.Button == MouseButtons.Left)
			{
				_ptSelRectEnd = point;
				DrawRubberbandRect(_ptSelRectStart, _ptSelRectEnd);
			}
			else
			{
				EraseRubberbandLine();
			}
		}
		if (e.Button == MouseButtons.Left)
		{
			MaybePerformAutoScroll(e.Location);
		}
	}

	protected override void OnMouseUp(MouseEventArgs e)
	{
		if (_mouseTool == MouseTool.Panning)
		{
			base.Capture = false;
			return;
		}
		base.OnMouseUp(e);
		Point pointCanvas = PointToCanvas(new Point(e.X, e.Y));
		GfxCell cellAt = GetCellAt(pointCanvas);
		if (cellAt != null)
		{
			Point point = PointToCell(cellAt, pointCanvas);
			MouseEventArgs e2 = new MouseEventArgs(e.Button, e.Clicks, point.X, point.Y, e.Delta);
			cellAt.RaiseMouseUp(e2);
		}
		bool bShift = (Control.ModifierKeys & Keys.Shift) > Keys.None;
		bool bCtrl = (Control.ModifierKeys & Keys.Control) > Keys.None;
		if ((_cellSelectionHandler == null || !_cellSelectionHandler(FocusedCell, cellAt, bShift, bCtrl, GfxSelectionEvent.MouseUp)) && cellAt != null && !ShiftOrCtrl)
		{
			if (cellAt.UserCanSelect)
			{
				DeselectAllBut(cellAt);
				FocusedCell = cellAt;
			}
			else
			{
				DeselectAll();
				FocusedCell = null;
			}
		}
		if (_ptSelRectStart != Point.Empty || _ptSelRectEnd != Point.Empty)
		{
			int num = Math.Min(_ptSelRectStart.X, _ptSelRectEnd.X);
			int num2 = Math.Min(_ptSelRectStart.Y, _ptSelRectEnd.Y);
			int num3 = Math.Abs(_ptSelRectStart.X - _ptSelRectEnd.X);
			foreach (GfxCell item in GetTopLevelCellsIn(new Rectangle(num, num2, num3, Math.Abs(_ptSelRectStart.Y - _ptSelRectEnd.Y))))
			{
				if (item.UserCanSelect)
				{
					SelectCell(item, bSelect: true);
					FocusedCell = item;
				}
			}
		}
		_ptSelRectStart = Point.Empty;
		_ptSelRectEnd = Point.Empty;
		EraseRubberbandRect();
		base.Capture = false;
	}

	protected override void OnMouseWheel(MouseEventArgs e)
	{
		if ((Control.ModifierKeys & Keys.Control) != 0)
		{
			ZoomDirection zoomDirection = GetZoomDirection(e);
			ZoomByMouseWheel(zoomDirection);
		}
		else
		{
			base.OnMouseWheel(e);
		}
	}

	protected override void OnPaint(PaintEventArgs e)
	{
		base.OnPaint(e);
		UpdateMatrices(out var bHasScrolled);
		UpdateAutoScroll();
		if (bHasScrolled && _magnifierBitmap != null)
		{
			_magnifierBitmap.Dispose();
			_magnifierBitmap = null;
		}
		e.Graphics.FillRectangle(Brushes.White, e.ClipRectangle);
		e.Graphics.FillRectangle(Brushes.White, ZoomButtonBounds);
		e.Graphics.FillRectangle(Brushes.White, ZoomValueBounds);
		e.Graphics.FillRectangle(Brushes.White, MagnifierButtonBounds);
		e.Graphics.FillRectangle(Brushes.White, PanningButtonBounds);
		e.Graphics.FillRectangle(Brushes.White, PointerButtonBounds);
		e.Graphics.FillRectangle(Brushes.White, MagnifierWindowBounds);
		Matrix transform = e.Graphics.Transform;
		try
		{
			e.Graphics.Transform = _canvasToControl;
			Point[] array = new Point[2]
			{
				new Point(e.ClipRectangle.Left, e.ClipRectangle.Top),
				new Point(e.ClipRectangle.Right, e.ClipRectangle.Bottom)
			};
			_controlToCanvas.TransformPoints(array);
			PaintEventArgs e2 = new PaintEventArgs(e.Graphics, new Rectangle(array[0].X, array[0].Y, array[1].X - array[0].X, array[1].Y - array[0].Y));
			OnAdditionalPaintBelow(e2);
			GfxCellCollection topLevelPaintCellsIn = GetTopLevelPaintCellsIn(RectangleToCanvas(e.ClipRectangle));
			foreach (GfxCell item in topLevelPaintCellsIn)
			{
				PaintCellBelowCellLayer(e, item);
			}
			foreach (GfxCell item2 in topLevelPaintCellsIn)
			{
				PaintCellCellLayer(e, item2);
			}
			foreach (GfxCell item3 in topLevelPaintCellsIn)
			{
				PaintCellAboveCellLayer(e, item3);
			}
			OnAdditionalPaint(e2);
			if (_danglingCells != null)
			{
				GfxCell[] danglingCells = _danglingCells;
				foreach (GfxCell cell in danglingCells)
				{
					PaintDanglingCell(e, cell);
				}
			}
			if (_ptRubberbandLineStart != Point.Empty || _ptRubberbandLineEnd != Point.Empty)
			{
				PaintRubberbandLine(e, _ptRubberbandLineStart, _ptRubberbandLineEnd);
			}
			if (_ptRubberbandRectStart != Point.Empty || _ptRubberbandRectEnd != Point.Empty)
			{
				PaintRubberbandRect(e, _ptRubberbandRectStart, _ptRubberbandRectEnd);
			}
		}
		finally
		{
			e.Graphics.Transform = transform;
		}
		if (_bZoomButtonVisible)
		{
			ControlPaint.DrawButton(e.Graphics, ZoomButtonBounds, ButtonState.Flat);
			e.Graphics.DrawIcon(_zoomIcon, ZoomButtonBounds.Left + (ZoomButtonBounds.Width - 16) / 2, ZoomButtonBounds.Top + (ZoomButtonBounds.Height - 16) / 2);
			ControlPaint.DrawButton(e.Graphics, ZoomValueBounds, ButtonState.Flat);
			System.Windows.Forms.TextRenderer.DrawText(e.Graphics, $"{(int)Math.Round(ZoomFactor * 100f):d} %", Font, ZoomValueBounds, Color.Black, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter);
			ControlPaint.DrawButton(e.Graphics, MagnifierButtonBounds, ButtonState.Flat);
			if (MouseTool == MouseTool.Magnifier)
			{
				e.Graphics.FillRectangle(Brushes.White, new Rectangle(MagnifierButtonBounds.X + 1, MagnifierButtonBounds.Y + 1, MagnifierButtonBounds.Width - 2, MagnifierButtonBounds.Height - 2));
			}
			e.Graphics.DrawIcon(_magnifierIcon, MagnifierButtonBounds.Left + (MagnifierButtonBounds.Width - 16) / 2, MagnifierButtonBounds.Top + (MagnifierButtonBounds.Height - 16) / 2);
			ControlPaint.DrawButton(e.Graphics, PanningButtonBounds, ButtonState.Flat);
			if (MouseTool == MouseTool.Panning)
			{
				e.Graphics.FillRectangle(Brushes.White, new Rectangle(PanningButtonBounds.X + 1, PanningButtonBounds.Y + 1, PanningButtonBounds.Width - 2, PanningButtonBounds.Height - 2));
			}
			e.Graphics.DrawIcon(_panningIcon, PanningButtonBounds.Left + (PanningButtonBounds.Width - 16) / 2, PanningButtonBounds.Top + (PanningButtonBounds.Height - 16) / 2);
			ControlPaint.DrawButton(e.Graphics, PointerButtonBounds, ButtonState.Flat);
			if (MouseTool == MouseTool.Pointer)
			{
				e.Graphics.FillRectangle(Brushes.White, new Rectangle(PointerButtonBounds.X + 1, PointerButtonBounds.Y + 1, PointerButtonBounds.Width - 2, PointerButtonBounds.Height - 2));
			}
			e.Graphics.DrawIcon(_pointerIcon, PointerButtonBounds.Left + (PointerButtonBounds.Width - 16) / 2, PointerButtonBounds.Top + (PointerButtonBounds.Height - 16) / 2);
			if (MouseTool == MouseTool.Magnifier)
			{
				e.Graphics.FillRectangle(Brushes.White, MagnifierWindowBounds);
				using (Pen pen = new Pen(Color.Black, 3f))
				{
					e.Graphics.DrawRectangle(pen, MagnifierWindowBounds);
				}
				Rectangle magnifierWindowBounds = MagnifierWindowBounds;
				if (_magnifierBitmap == null)
				{
					Rectangle clipRect = RectangleToCanvas(base.ClientRectangle);
					clipRect.X -= magnifierWindowBounds.Width / 2;
					clipRect.Width += magnifierWindowBounds.Width;
					clipRect.Y -= magnifierWindowBounds.Height / 2;
					clipRect.Height += magnifierWindowBounds.Height;
					try
					{
						_magnifierBitmap = new Bitmap(clipRect.Width, clipRect.Height);
					}
					catch
					{
					}
					if (_magnifierBitmap != null)
					{
						using (Graphics graphics = Graphics.FromImage(_magnifierBitmap))
						{
							Matrix matrix = new Matrix();
							matrix.Translate(-clipRect.X, -clipRect.Y);
							matrix.Scale(1f, 1f);
							graphics.Transform = matrix;
							Rectangle clientRectangle = base.ClientRectangle;
							clientRectangle.X -= magnifierWindowBounds.Width / 2;
							clientRectangle.Width += magnifierWindowBounds.Width;
							clientRectangle.Y -= magnifierWindowBounds.Height / 2;
							clientRectangle.Height += magnifierWindowBounds.Height;
							PaintEventArgs paintEventArgs = new PaintEventArgs(graphics, clientRectangle);
							PaintEventArgs e3 = new PaintEventArgs(graphics, clipRect);
							OnAdditionalPaintBelow(e3);
							GfxCellCollection topLevelPaintCellsIn2 = GetTopLevelPaintCellsIn(RectangleToCanvas(paintEventArgs.ClipRectangle));
							foreach (GfxCell item4 in topLevelPaintCellsIn2)
							{
								PaintCellBelowCellLayer(paintEventArgs, item4);
							}
							foreach (GfxCell item5 in topLevelPaintCellsIn2)
							{
								PaintCellCellLayer(paintEventArgs, item5);
							}
							foreach (GfxCell item6 in topLevelPaintCellsIn2)
							{
								PaintCellAboveCellLayer(paintEventArgs, item6);
							}
							OnAdditionalPaint(e3);
						}
						Point pointControl = PointToClient(Control.MousePosition);
						Point point = PointToCanvas(pointControl);
						Rectangle rectangle = RectangleToCanvas(base.ClientRectangle);
						Rectangle srcRect = new Rectangle(point.X - rectangle.X, point.Y - rectangle.Y, magnifierWindowBounds.Width - 6, magnifierWindowBounds.Height - 6);
						e.Graphics.DrawImage(_magnifierBitmap, new Rectangle(magnifierWindowBounds.X + 3, magnifierWindowBounds.Y + 3, magnifierWindowBounds.Width - 6, magnifierWindowBounds.Height - 6), srcRect, GraphicsUnit.Pixel);
					}
					else
					{
						string text = "Magnifier Cannot Be Displayed";
						System.Windows.Forms.TextRenderer.DrawText(e.Graphics, text, Font, MagnifierWindowBounds, Color.Black, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.WordBreak);
					}
				}
			}
		}
		if (bHasScrolled)
		{
			Invalidate();
		}
		OnPaintOverlay(e);
	}

	protected virtual void OnPaintOverlay(PaintEventArgs e)
	{
		if (_ehPaintOverlay != null)
		{
			object[] args = new object[2] { this, e };
			_ehPaintOverlay.Invoke(args);
		}
	}

	protected override void OnQueryContinueDrag(QueryContinueDragEventArgs qcdevent)
	{
		base.OnQueryContinueDrag(qcdevent);
		Point mousePosition = PointToClient(Control.MousePosition);
		MaybePerformAutoScroll(mousePosition);
	}

	protected virtual void OnSelectionChanged(EventArgs e)
	{
		if (_nBeginOmitSelectionChangedEvent > 0)
		{
			_bSelectionChangedOccurred = true;
			return;
		}
		_bSelectionChangedOccurred = false;
		if (_ehSelectionChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehSelectionChanged.Invoke(args);
		}
	}

	protected override void OnSizeChanged(EventArgs e)
	{
		base.OnSizeChanged(e);
		Repaint();
	}

	private void OnSubCellAdded(object sender, GfxCellEventArgs e)
	{
		AttachCell(e.Cell);
	}

	private void OnSubCellRemoved(object sender, GfxCellEventArgs e)
	{
		DetachCell(e.Cell);
	}

	private void OnZoomArbitrary(object sender, EventArgs e)
	{
		ZoomDialog zoomDialog = new ZoomDialog
		{
			ZoomFactor = ZoomFactor
		};
		if (zoomDialog.ShowDialog(this) == DialogResult.OK)
		{
			ZoomFactor = zoomDialog.ZoomFactor;
		}
	}

	protected virtual void OnZoomFactorChanged(EventArgs e)
	{
		if (_ehZoomFactorChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehZoomFactorChanged.Invoke(args);
		}
	}

	private void PaintCellAboveCellLayer(PaintEventArgs e, GfxCell cell)
	{
		if (cell.Visible)
		{
			cell.RaisePaintAboveCellLayer(e);
		}
	}

	private void PaintCellBelowCellLayer(PaintEventArgs e, GfxCell cell)
	{
		if (cell.Visible)
		{
			cell.RaisePaintBelowCellLayer(e);
		}
	}

	private void PaintCellCellLayer(PaintEventArgs e, GfxCell cell)
	{
		if (cell.Visible)
		{
			cell.RaisePaintCellLayer(e);
		}
		foreach (GfxCell cell2 in cell.Cells)
		{
			PaintCellBelowCellLayer(e, cell2);
			PaintCellCellLayer(e, cell2);
			PaintCellAboveCellLayer(e, cell2);
		}
	}

	private void PaintDanglingCell(PaintEventArgs e, GfxCell cell)
	{
		if (cell.Visible)
		{
			Rectangle absoluteBounds = cell.AbsoluteBounds;
			absoluteBounds.Offset(_danglingOffset);
			e.Graphics.FillRectangle(_danglingBrush, absoluteBounds);
		}
		foreach (GfxCell cell2 in cell.Cells)
		{
			PaintDanglingCell(e, cell2);
		}
	}

	private void PaintRubberbandLine(PaintEventArgs e, Point ptStart, Point ptEnd)
	{
		using Pen pen = new Pen(ForeColor);
		e.Graphics.DrawLine(pen, ptStart, ptEnd);
	}

	private void PaintRubberbandRect(PaintEventArgs e, Point ptStart, Point ptEnd)
	{
		int num = Math.Min(ptStart.X, ptEnd.X);
		int num2 = Math.Min(ptStart.Y, ptEnd.Y);
		int num3 = Math.Abs(ptStart.X - ptEnd.X);
		int num4 = Math.Abs(ptStart.Y - ptEnd.Y);
		e.Graphics.DrawRectangle(_rubberbandRectPen, num, num2, num3, num4);
	}

	public Point PointToCanvas(Point pointControl)
	{
		Point[] array = new Point[1] { pointControl };
		_controlToCanvas.TransformPoints(array);
		return array[0];
	}

	public Point PointToCanvas(GfxCell cell, Point pointCell)
	{
		if (cell == null)
		{
			throw new ArgumentNullException("cell");
		}
		Point absoluteLocation = cell.AbsoluteLocation;
		return new Point(absoluteLocation.X + pointCell.X, absoluteLocation.Y + pointCell.Y);
	}

	public Point PointToCell(GfxCell cell, Point pointCanvas)
	{
		if (cell == null)
		{
			throw new ArgumentNullException("cell");
		}
		Point absoluteLocation = cell.AbsoluteLocation;
		return new Point(pointCanvas.X - absoluteLocation.X, pointCanvas.Y - absoluteLocation.Y);
	}

	public Point PointToControl(Point pointCanvas)
	{
		Point[] array = new Point[1] { pointCanvas };
		_canvasToControl.TransformPoints(array);
		return array[0];
	}

	public void Print(PaintEventArgs e)
	{
		Print(e, considerClipRect: false);
	}

	public void Print(PaintEventArgs e, bool considerClipRect)
	{
		Point[] array = new Point[2]
		{
			new Point(e.ClipRectangle.Left, e.ClipRectangle.Top),
			new Point(e.ClipRectangle.Right, e.ClipRectangle.Bottom)
		};
		_controlToCanvas.TransformPoints(array);
		PaintEventArgs e2 = new PaintEventArgs(e.Graphics, new Rectangle(array[0].X, array[0].Y, array[1].X - array[0].X, array[1].Y - array[0].Y));
		OnAdditionalPaintBelow(e2);
		GfxCellCollection gfxCellCollection = (considerClipRect ? GetTopLevelPaintCellsIn(e.ClipRectangle) : _cells);
		foreach (GfxCell item in gfxCellCollection)
		{
			PaintCellBelowCellLayer(e, item);
		}
		foreach (GfxCell item2 in gfxCellCollection)
		{
			PaintCellCellLayer(e, item2);
		}
		foreach (GfxCell item3 in gfxCellCollection)
		{
			PaintCellAboveCellLayer(e, item3);
		}
		OnAdditionalPaint(e2);
	}

	internal void RaiseCellAdded(GfxCellEventArgs e)
	{
		AttachCell(e.Cell);
		Repaint();
		OnCellAdded(e);
	}

	internal void RaiseCellRemoved(GfxCellEventArgs e)
	{
		DetachCell(e.Cell);
		Repaint();
		OnCellRemoved(e);
	}

	public Rectangle RectangleToCanvas(Rectangle rectControl)
	{
		Point[] array = new Point[2]
		{
			new Point(rectControl.Left, rectControl.Top),
			new Point(rectControl.Right, rectControl.Bottom)
		};
		_controlToCanvas.TransformPoints(array);
		return new Rectangle(array[0].X, array[0].Y, array[1].X - array[0].X, array[1].Y - array[0].Y);
	}

	public Rectangle RectangleToCanvas(GfxCell cell, Rectangle rectCell)
	{
		return new Rectangle(PointToCanvas(cell, rectCell.Location), rectCell.Size);
	}

	public Rectangle RectangleToCell(GfxCell cell, Rectangle rectCanvas)
	{
		return new Rectangle(PointToCell(cell, rectCanvas.Location), rectCanvas.Size);
	}

	public Rectangle RectangleToControl(Rectangle rectCanvas)
	{
		Point[] array = new Point[2]
		{
			new Point(rectCanvas.Left, rectCanvas.Top),
			new Point(rectCanvas.Right, rectCanvas.Bottom)
		};
		_canvasToControl.TransformPoints(array);
		return new Rectangle(array[0].X, array[0].Y, array[1].X - array[0].X, array[1].Y - array[0].Y);
	}

	public void Repaint()
	{
		if (_nBeginUpdate == 0)
		{
			if (_magnifierBitmap != null)
			{
				_magnifierBitmap.Dispose();
				_magnifierBitmap = null;
			}
			Invalidate();
		}
	}

	public void SelectCell(GfxCell cell, bool bSelect)
	{
		bool flag = IsCellSelected(cell);
		if (bSelect)
		{
			if (!flag)
			{
				_selectedCells.Add(cell);
			}
		}
		else if (flag)
		{
			_selectedCells.Remove(cell);
		}
		if (bSelect ^ flag)
		{
			_cachedSelectedCells = null;
			cell.RaiseSelectedChanged(EventArgs.Empty);
			OnSelectionChanged(EventArgs.Empty);
		}
	}

	public bool SetDanglingCells(GfxCell[] cells, Point offset)
	{
		_danglingCells = cells;
		_danglingOffset = offset;
		if (_danglingCells != null)
		{
			GfxCell[] danglingCells = _danglingCells;
			for (int i = 0; i < danglingCells.Length; i++)
			{
				Rectangle absoluteBounds = danglingCells[i].AbsoluteBounds;
				absoluteBounds.Offset(_danglingOffset);
				if (absoluteBounds.X < 0 || absoluteBounds.Y < 0)
				{
					Refresh();
					return false;
				}
				if (DanglingCellsArea != null)
				{
					if (DanglingCellsArea.MustFullyContain && !DanglingCellsArea.Rectangle.Contains(absoluteBounds))
					{
						Refresh();
						return false;
					}
					if (!DanglingCellsArea.MustFullyContain && !DanglingCellsArea.Rectangle.IntersectsWith(absoluteBounds))
					{
						Refresh();
						return false;
					}
				}
			}
		}
		Refresh();
		return true;
	}

	private void UpdateAutoScroll()
	{
		if (!_bAutoUpdateCanvasSize)
		{
			return;
		}
		_canvasSize = Size.Empty;
		if (_cells != null)
		{
			foreach (GfxCell cell in _cells)
			{
				UpdateTotalRectHelper(cell, Point.Empty, ref _canvasSize);
			}
		}
		if (_danglingCells != null)
		{
			foreach (GfxCell cell2 in _cells)
			{
				UpdateTotalRectHelper(cell2, _danglingOffset, ref _canvasSize);
			}
		}
		_canvasSize.Width = Math.Max(_canvasSize.Width, _minimumCanvasSize.Width);
		_canvasSize.Height = Math.Max(_canvasSize.Height, _minimumCanvasSize.Height);
		_canvasSize.Width += 32;
		_canvasSize.Height += 32;
		Size autoScrollMinSize = new Size((int)Math.Ceiling((float)_canvasSize.Width * _fZoomFactor), (int)Math.Ceiling((float)_canvasSize.Height * _fZoomFactor));
		base.AutoScrollMinSize = autoScrollMinSize;
	}

	private void UpdateMatrices(out bool bHasScrolled)
	{
		bHasScrolled = base.AutoScrollPosition != _ptOldAutoScrollPosition;
		_ptOldAutoScrollPosition = base.AutoScrollPosition;
		_canvasToControl.Reset();
		_canvasToControl.Translate(base.AutoScrollPosition.X, base.AutoScrollPosition.Y);
		_canvasToControl.Scale(_fZoomFactor, _fZoomFactor);
		_controlToCanvas = _canvasToControl.Clone();
		_controlToCanvas.Invert();
		if (_magnifierBitmap != null)
		{
			_magnifierBitmap.Dispose();
			_magnifierBitmap = null;
		}
	}

	private void UpdateTotalRectHelper(GfxCell cell, Point offset, ref Size size)
	{
		Rectangle absoluteBounds = cell.AbsoluteBounds;
		absoluteBounds.Offset(offset);
		size.Width = Math.Max(size.Width, absoluteBounds.Right);
		size.Height = Math.Max(size.Height, absoluteBounds.Bottom);
		foreach (GfxCell cell2 in cell.Cells)
		{
			UpdateTotalRectHelper(cell2, offset, ref size);
		}
	}

	protected override void WndProc(ref Message m)
	{
		if (m.Msg == 61 && m.LParam == new IntPtr(-25))
		{
			m.Result = AutomationInteropProvider.ReturnRawElementProvider(base.Handle, m.WParam, m.LParam, Provider);
		}
		else
		{
			base.WndProc(ref m);
		}
	}

	private void ZoomByMouseWheel(ZoomDirection zoomDirection)
	{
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

	public bool ZoomControlsContain(Point pt)
	{
		if (!ZoomButtonBounds.Contains(pt) && !ZoomValueBounds.Contains(pt) && !MagnifierButtonBounds.Contains(pt) && !PanningButtonBounds.Contains(pt))
		{
			return PointerButtonBounds.Contains(pt);
		}
		return true;
	}
}
