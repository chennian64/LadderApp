using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public abstract class GfxCell
{
	private GfxCellAttributes _attributes = new GfxCellAttributes();

	private bool _bEnabled = true;

	private Rectangle _bounds = new Rectangle(20, 20, 150, 70);

	private bool _bVisible = true;

	private GfxCellCollection _cells;

	private GfxCellCollection _container;

	private WeakMulticastDelegate _ehAllAttributesChanged;

	private WeakMulticastDelegate _ehAttributeChanged;

	private WeakMulticastDelegate _ehCellAdded;

	private WeakMulticastDelegate _ehCellRemoved;

	private WeakMulticastDelegate _ehClick;

	private WeakMulticastDelegate _ehDoubleClick;

	private WeakMulticastDelegate _ehEnabledChanged;

	private WeakMulticastDelegate _ehEnter;

	private WeakMulticastDelegate _ehGotFocus;

	private WeakMulticastDelegate _ehKeyDown;

	private WeakMulticastDelegate _ehKeyPress;

	private WeakMulticastDelegate _ehKeyUp;

	private WeakMulticastDelegate _ehLeave;

	private WeakMulticastDelegate _ehLocationChanged;

	private WeakMulticastDelegate _ehLostFocus;

	private WeakMulticastDelegate _ehMouseDown;

	private WeakMulticastDelegate _ehMouseEnter;

	private WeakMulticastDelegate _ehMouseLeave;

	private WeakMulticastDelegate _ehMouseMove;

	private WeakMulticastDelegate _ehMouseUp;

	private WeakMulticastDelegate _ehNameChanged;

	private WeakMulticastDelegate _ehPaintAboveCellLayer;

	private WeakMulticastDelegate _ehPaintBelowCellLayer;

	private WeakMulticastDelegate _ehPaintCellLayer;

	private WeakMulticastDelegate _ehParentChanged;

	private WeakMulticastDelegate _ehSelectedChanged;

	private WeakMulticastDelegate _ehSizeChanged;

	private WeakMulticastDelegate _ehTagChanged;

	private WeakMulticastDelegate _ehTextChanged;

	private WeakMulticastDelegate _ehVisibleChanged;

	private string _stName;

	private string _stText;

	private object _tag;

	private static readonly GfxCellAttributes DEFAULT_ATTRIBUTES;

	public Rectangle AbsoluteBounds => new Rectangle(AbsoluteLocation, Size);

	public Point AbsoluteLocation
	{
		get
		{
			Point location = Location;
			for (GfxCell parent = Parent; parent != null; parent = parent.Parent)
			{
				location.X += parent.Location.X;
				location.Y += parent.Location.Y;
			}
			return location;
		}
	}

	public GfxCellAttributes Attributes
	{
		get
		{
			return _attributes;
		}
		set
		{
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (value != _attributes)
			{
				_attributes = value;
				OnAllAttributesChanged(EventArgs.Empty);
			}
		}
	}

	protected Color BackColor => (Color)GetAttribute(StandardCellAttributes.BACK_COLOR);

	public int Bottom => _bounds.Bottom;

	public Rectangle Bounds
	{
		get
		{
			return _bounds;
		}
		set
		{
			Location = value.Location;
			Size = value.Size;
		}
	}

	public GfxCellCollection Cells => _cells;

	internal GfxCellCollection Container
	{
		get
		{
			return _container;
		}
		set
		{
			GfxCell parent = Parent;
			_container = value;
			if (Parent != parent)
			{
				OnParentChanged(EventArgs.Empty);
			}
		}
	}

	public bool ContainsFocus
	{
		get
		{
			if (Control != null)
			{
				for (GfxCell gfxCell = Control.FocusedCell; gfxCell != null; gfxCell = gfxCell.Parent)
				{
					if (gfxCell == this)
					{
						return true;
					}
				}
			}
			return false;
		}
	}

	public GfxEdControl Control
	{
		get
		{
			GfxCell topLevelParent = TopLevelParent;
			if (topLevelParent != null && topLevelParent.Container != null)
			{
				return topLevelParent.Container.OwningControl;
			}
			return null;
		}
	}

	public static GfxCellAttributes DefaultAttributes => (GfxCellAttributes)DEFAULT_ATTRIBUTES.Clone();

	public abstract Rectangle DisplayRectangle { get; }

	public bool Enabled
	{
		get
		{
			if (Parent != null && !Parent.Enabled)
			{
				return false;
			}
			return _bEnabled;
		}
	}

	public bool Focused
	{
		get
		{
			if (Control == null)
			{
				return false;
			}
			return Control.FocusedCell == this;
		}
	}

	protected Font Font => (Font)GetAttribute(StandardCellAttributes.FONT);

	protected Color ForeColor => (Color)GetAttribute(StandardCellAttributes.FORE_COLOR);

	public bool HasChildren => _cells.Count > 0;

	public int Height
	{
		get
		{
			return Size.Height;
		}
		set
		{
			Size = new Size(Size.Width, value);
		}
	}

	public int Left
	{
		get
		{
			return Location.X;
		}
		set
		{
			Location = new Point(value, Location.Y);
		}
	}

	public bool LocalEnabled
	{
		get
		{
			return _bEnabled;
		}
		set
		{
			bool enabled = Enabled;
			_bEnabled = value;
			if (Enabled != enabled)
			{
				Invalidate();
				OnEnabledChanged(EventArgs.Empty);
			}
		}
	}

	public bool LocalVisible
	{
		get
		{
			return _bVisible;
		}
		set
		{
			bool visible = Visible;
			_bVisible = value;
			if (Visible != visible)
			{
				Invalidate();
				OnVisibleChanged(EventArgs.Empty);
			}
		}
	}

	public Point Location
	{
		get
		{
			return _bounds.Location;
		}
		set
		{
			if (value != _bounds.Location)
			{
				Invalidate();
				_bounds.Location = value;
				Invalidate();
				OnLocationChanged(EventArgs.Empty);
			}
		}
	}

	public string Name
	{
		get
		{
			return _stName;
		}
		set
		{
			if (value != _stName)
			{
				_stName = value;
				OnNameChanged(EventArgs.Empty);
			}
		}
	}

	public GfxCell Parent
	{
		get
		{
			if (_container == null)
			{
				return null;
			}
			return _container.OwningCell;
		}
	}

	public abstract Size PreferredSize { get; }

	public int Right => _bounds.Right;

	public bool Selected
	{
		get
		{
			if (Control == null)
			{
				return false;
			}
			return Control.IsCellSelected(this);
		}
		set
		{
			if (Control != null)
			{
				Control.SelectCell(this, value);
			}
		}
	}

	public Size Size
	{
		get
		{
			return _bounds.Size;
		}
		set
		{
			if (value != _bounds.Size)
			{
				Invalidate();
				_bounds.Size = value;
				Invalidate();
				OnSizeChanged(EventArgs.Empty);
			}
		}
	}

	public object Tag
	{
		get
		{
			return _tag;
		}
		set
		{
			if (value != _tag)
			{
				_tag = value;
				OnTagChanged(EventArgs.Empty);
			}
		}
	}

	public string Text
	{
		get
		{
			return _stText;
		}
		set
		{
			if (value != _stText)
			{
				string stText = _stText;
				_stText = value;
				OnTextChanged(new GfxCellTextChangedEventArgs(this, stText, value));
			}
		}
	}

	public int Top
	{
		get
		{
			return Location.Y;
		}
		set
		{
			Location = new Point(Location.X, value);
		}
	}

	public GfxCell TopLevelParent
	{
		get
		{
			if (Parent == null)
			{
				return this;
			}
			return Parent.TopLevelParent;
		}
	}

	public abstract bool UserCanMove { get; }

	public abstract bool UserCanResize { get; }

	public abstract bool UserCanSelect { get; }

	public virtual bool UserCanSelectByKeyboard => UserCanSelect;

	public bool Visible
	{
		get
		{
			if (Parent != null && !Parent.Visible)
			{
				return false;
			}
			return _bVisible;
		}
	}

	public int Width
	{
		get
		{
			return Size.Width;
		}
		set
		{
			Size = new Size(value, Size.Height);
		}
	}

	public event EventHandler AllAttributesChanged
	{
		add
		{
			_ehAllAttributesChanged = WeakMulticastDelegate.CombineUnique(_ehAllAttributesChanged, value);
		}
		remove
		{
			_ehAllAttributesChanged = WeakMulticastDelegate.Remove(_ehAllAttributesChanged, value);
		}
	}

	public event GfxCellAttributesEventHandler AttributeChanged
	{
		add
		{
			_ehAttributeChanged = WeakMulticastDelegate.CombineUnique(_ehAttributeChanged, value);
		}
		remove
		{
			_ehAttributeChanged = WeakMulticastDelegate.Remove(_ehAttributeChanged, value);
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

	public event EventHandler Click
	{
		add
		{
			_ehClick = WeakMulticastDelegate.CombineUnique(_ehClick, value);
		}
		remove
		{
			_ehClick = WeakMulticastDelegate.Remove(_ehClick, value);
		}
	}

	public event EventHandler DoubleClick
	{
		add
		{
			_ehDoubleClick = WeakMulticastDelegate.CombineUnique(_ehDoubleClick, value);
		}
		remove
		{
			_ehDoubleClick = WeakMulticastDelegate.Remove(_ehDoubleClick, value);
		}
	}

	public event EventHandler EnabledChanged
	{
		add
		{
			_ehEnabledChanged = WeakMulticastDelegate.CombineUnique(_ehEnabledChanged, value);
		}
		remove
		{
			_ehEnabledChanged = WeakMulticastDelegate.Remove(_ehEnabledChanged, value);
		}
	}

	public event EventHandler Enter
	{
		add
		{
			_ehEnter = WeakMulticastDelegate.CombineUnique(_ehEnter, value);
		}
		remove
		{
			_ehEnter = WeakMulticastDelegate.Remove(_ehEnter, value);
		}
	}

	public event EventHandler GotFocus
	{
		add
		{
			_ehGotFocus = WeakMulticastDelegate.CombineUnique(_ehGotFocus, value);
		}
		remove
		{
			_ehGotFocus = WeakMulticastDelegate.Remove(_ehGotFocus, value);
		}
	}

	public event KeyEventHandler KeyDown
	{
		add
		{
			_ehKeyDown = WeakMulticastDelegate.CombineUnique(_ehKeyDown, value);
		}
		remove
		{
			_ehKeyDown = WeakMulticastDelegate.Remove(_ehKeyDown, value);
		}
	}

	public event KeyPressEventHandler KeyPress
	{
		add
		{
			_ehKeyPress = WeakMulticastDelegate.CombineUnique(_ehKeyPress, value);
		}
		remove
		{
			_ehKeyPress = WeakMulticastDelegate.Remove(_ehKeyPress, value);
		}
	}

	public event KeyEventHandler KeyUp
	{
		add
		{
			_ehKeyUp = WeakMulticastDelegate.CombineUnique(_ehKeyUp, value);
		}
		remove
		{
			_ehKeyUp = WeakMulticastDelegate.Remove(_ehKeyUp, value);
		}
	}

	public event EventHandler Leave
	{
		add
		{
			_ehLeave = WeakMulticastDelegate.CombineUnique(_ehLeave, value);
		}
		remove
		{
			_ehLeave = WeakMulticastDelegate.Remove(_ehLeave, value);
		}
	}

	public event EventHandler LocationChanged
	{
		add
		{
			_ehLocationChanged = WeakMulticastDelegate.CombineUnique(_ehLocationChanged, value);
		}
		remove
		{
			_ehLocationChanged = WeakMulticastDelegate.Remove(_ehLocationChanged, value);
		}
	}

	public event EventHandler LostFocus
	{
		add
		{
			_ehLostFocus = WeakMulticastDelegate.CombineUnique(_ehLostFocus, value);
		}
		remove
		{
			_ehLostFocus = WeakMulticastDelegate.Remove(_ehLostFocus, value);
		}
	}

	public event MouseEventHandler MouseDown
	{
		add
		{
			_ehMouseDown = WeakMulticastDelegate.CombineUnique(_ehMouseDown, value);
		}
		remove
		{
			_ehMouseDown = WeakMulticastDelegate.Remove(_ehMouseDown, value);
		}
	}

	public event EventHandler MouseEnter
	{
		add
		{
			_ehMouseEnter = WeakMulticastDelegate.CombineUnique(_ehMouseEnter, value);
		}
		remove
		{
			_ehMouseEnter = WeakMulticastDelegate.Remove(_ehMouseEnter, value);
		}
	}

	public event EventHandler MouseLeave
	{
		add
		{
			_ehMouseLeave = WeakMulticastDelegate.CombineUnique(_ehMouseLeave, value);
		}
		remove
		{
			_ehMouseLeave = WeakMulticastDelegate.Remove(_ehMouseLeave, value);
		}
	}

	public event MouseEventHandler MouseMove
	{
		add
		{
			_ehMouseMove = WeakMulticastDelegate.CombineUnique(_ehMouseMove, value);
		}
		remove
		{
			_ehMouseMove = WeakMulticastDelegate.Remove(_ehMouseMove, value);
		}
	}

	public event MouseEventHandler MouseUp
	{
		add
		{
			_ehMouseUp = WeakMulticastDelegate.CombineUnique(_ehMouseUp, value);
		}
		remove
		{
			_ehMouseUp = WeakMulticastDelegate.Remove(_ehMouseUp, value);
		}
	}

	public event EventHandler NameChanged
	{
		add
		{
			_ehNameChanged = WeakMulticastDelegate.CombineUnique(_ehNameChanged, value);
		}
		remove
		{
			_ehNameChanged = WeakMulticastDelegate.Remove(_ehNameChanged, value);
		}
	}

	public event PaintEventHandler PaintAboveCellLayer
	{
		add
		{
			_ehPaintAboveCellLayer = WeakMulticastDelegate.CombineUnique(_ehPaintAboveCellLayer, value);
		}
		remove
		{
			_ehPaintAboveCellLayer = WeakMulticastDelegate.Remove(_ehPaintAboveCellLayer, value);
		}
	}

	public event PaintEventHandler PaintBelowCellLayer
	{
		add
		{
			_ehPaintBelowCellLayer = WeakMulticastDelegate.CombineUnique(_ehPaintBelowCellLayer, value);
		}
		remove
		{
			_ehPaintBelowCellLayer = WeakMulticastDelegate.Remove(_ehPaintBelowCellLayer, value);
		}
	}

	public event PaintEventHandler PaintCellLayer
	{
		add
		{
			_ehPaintCellLayer = WeakMulticastDelegate.CombineUnique(_ehPaintCellLayer, value);
		}
		remove
		{
			_ehPaintCellLayer = WeakMulticastDelegate.Remove(_ehPaintCellLayer, value);
		}
	}

	public event EventHandler ParentChanged
	{
		add
		{
			_ehParentChanged = WeakMulticastDelegate.CombineUnique(_ehParentChanged, value);
		}
		remove
		{
			_ehParentChanged = WeakMulticastDelegate.Remove(_ehParentChanged, value);
		}
	}

	public event EventHandler SelectedChanged
	{
		add
		{
			_ehSelectedChanged = WeakMulticastDelegate.CombineUnique(_ehSelectedChanged, value);
		}
		remove
		{
			_ehSelectedChanged = WeakMulticastDelegate.Remove(_ehSelectedChanged, value);
		}
	}

	public event EventHandler SizeChanged
	{
		add
		{
			_ehSizeChanged = WeakMulticastDelegate.CombineUnique(_ehSizeChanged, value);
		}
		remove
		{
			_ehSizeChanged = WeakMulticastDelegate.Remove(_ehSizeChanged, value);
		}
	}

	public event EventHandler TagChanged
	{
		add
		{
			_ehTagChanged = WeakMulticastDelegate.CombineUnique(_ehTagChanged, value);
		}
		remove
		{
			_ehTagChanged = WeakMulticastDelegate.Remove(_ehTagChanged, value);
		}
	}

	public event EventHandler<GfxCellTextChangedEventArgs> TextChanged
	{
		add
		{
			_ehTextChanged = WeakMulticastDelegate.CombineUnique(_ehTextChanged, value);
		}
		remove
		{
			_ehTextChanged = WeakMulticastDelegate.Remove(_ehTextChanged, value);
		}
	}

	public event EventHandler VisibleChanged
	{
		add
		{
			_ehVisibleChanged = WeakMulticastDelegate.CombineUnique(_ehVisibleChanged, value);
		}
		remove
		{
			_ehVisibleChanged = WeakMulticastDelegate.Remove(_ehVisibleChanged, value);
		}
	}

	static GfxCell()
	{
		DEFAULT_ATTRIBUTES = new GfxCellAttributes();
		DEFAULT_ATTRIBUTES.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		DEFAULT_ATTRIBUTES.Define(StandardCellAttributes.BACK_COLOR, Color.White);
		DEFAULT_ATTRIBUTES.Define(StandardCellAttributes.FONT, new Font(FontFamily.GenericSansSerif, 8.25f));
		DEFAULT_ATTRIBUTES.Define(StandardCellAttributes.CURSOR, Cursors.Default);
	}

	public GfxCell()
	{
		_attributes.Changed += OnAttributeChanged;
		_cells = new GfxCellCollection(this);
	}

	public bool Contains(GfxCell cell, bool bRecursive)
	{
		if (cell == null)
		{
			throw new ArgumentNullException("cell");
		}
		if (!bRecursive)
		{
			return cell.Parent == this;
		}
		while (cell.Parent != null)
		{
			if (cell.Parent == this)
			{
				return true;
			}
			cell = cell.Parent;
		}
		return false;
	}

	public void Focus()
	{
		if (Control != null)
		{
			Control.FocusedCell = this;
		}
	}

	public GfxCell GetChildAt(Point point)
	{
		foreach (GfxCell cell in _cells)
		{
			Rectangle bounds = cell.Bounds;
			if (bounds.Contains(point))
			{
				Point point2 = new Point(point.X - bounds.X, point.Y - bounds.Y);
				GfxCell childAt = cell.GetChildAt(point2);
				return (childAt != null) ? childAt : cell;
			}
		}
		return null;
	}

	public virtual Size GetPreferredSize(Graphics measurementGraphics)
	{
		return PreferredSize;
	}

	public void Invalidate()
	{
		if (Control != null)
		{
			Control.InvalidateCell(this);
		}
	}

	protected virtual void OnAllAttributesChanged(EventArgs e)
	{
		Invalidate();
		if (_ehAllAttributesChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehAllAttributesChanged.Invoke(args);
		}
	}

	protected virtual void OnAttributeChanged(GfxCellAttributesEventArgs e)
	{
		if (e == null)
		{
			throw new ArgumentNullException("e");
		}
		if (e.Attribute == StandardCellAttributes.FORE_COLOR || e.Attribute == StandardCellAttributes.BACK_COLOR || e.Attribute == StandardCellAttributes.FONT || e.Attribute == StandardCellAttributes.CURSOR)
		{
			Invalidate();
		}
		if (_ehAttributeChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehAttributeChanged.Invoke(args);
		}
	}

	private void OnAttributeChanged(object sender, GfxCellAttributesEventArgs e)
	{
		OnAttributeChanged(e);
	}

	protected virtual void OnCellAdded(GfxCellEventArgs e)
	{
		if (_ehCellAdded != null)
		{
			object[] args = new object[2] { this, e };
			_ehCellAdded.Invoke(args);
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

	protected virtual void OnClick(EventArgs e)
	{
		if (_ehClick != null)
		{
			object[] args = new object[2] { this, e };
			_ehClick.Invoke(args);
		}
	}

	protected virtual void OnDoubleClick(EventArgs e)
	{
		if (_ehDoubleClick != null)
		{
			object[] args = new object[2] { this, e };
			_ehDoubleClick.Invoke(args);
		}
	}

	protected virtual void OnEnabledChanged(EventArgs e)
	{
		if (_ehEnabledChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehEnabledChanged.Invoke(args);
		}
	}

	protected virtual void OnEnter(EventArgs e)
	{
		if (_ehEnter != null)
		{
			object[] args = new object[2] { this, e };
			_ehEnter.Invoke(args);
		}
	}

	protected virtual void OnGotFocus(EventArgs e)
	{
		if (_ehGotFocus != null)
		{
			object[] args = new object[2] { this, e };
			_ehGotFocus.Invoke(args);
		}
	}

	protected virtual void OnKeyDown(KeyEventArgs e)
	{
		if (_ehKeyDown != null)
		{
			object[] args = new object[2] { this, e };
			_ehKeyDown.Invoke(args);
		}
	}

	protected virtual void OnKeyPress(KeyPressEventArgs e)
	{
		if (_ehKeyPress != null)
		{
			object[] args = new object[2] { this, e };
			_ehKeyPress.Invoke(args);
		}
	}

	protected virtual void OnKeyUp(KeyEventArgs e)
	{
		if (_ehKeyUp != null)
		{
			object[] args = new object[2] { this, e };
			_ehKeyUp.Invoke(args);
		}
	}

	protected virtual void OnLeave(EventArgs e)
	{
		if (_ehLeave != null)
		{
			object[] args = new object[2] { this, e };
			_ehLeave.Invoke(args);
		}
	}

	protected virtual void OnLocationChanged(EventArgs e)
	{
		if (_ehLocationChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehLocationChanged.Invoke(args);
		}
	}

	protected virtual void OnLostFocus(EventArgs e)
	{
		if (_ehLostFocus != null)
		{
			object[] args = new object[2] { this, e };
			_ehLostFocus.Invoke(args);
		}
	}

	protected virtual void OnMouseDown(MouseEventArgs e)
	{
		if (_ehMouseDown != null)
		{
			object[] args = new object[2] { this, e };
			_ehMouseDown.Invoke(args);
		}
	}

	protected virtual void OnMouseEnter(EventArgs e)
	{
		if (_ehMouseEnter != null)
		{
			object[] args = new object[2] { this, e };
			_ehMouseEnter.Invoke(args);
		}
	}

	protected virtual void OnMouseLeave(EventArgs e)
	{
		if (_ehMouseLeave != null)
		{
			object[] args = new object[2] { this, e };
			_ehMouseLeave.Invoke(args);
		}
	}

	protected virtual void OnMouseMove(MouseEventArgs e)
	{
		if (_ehMouseMove != null)
		{
			object[] args = new object[2] { this, e };
			_ehMouseMove.Invoke(args);
		}
	}

	protected virtual void OnMouseUp(MouseEventArgs e)
	{
		if (_ehMouseUp != null)
		{
			object[] args = new object[2] { this, e };
			_ehMouseUp.Invoke(args);
		}
	}

	protected virtual void OnNameChanged(EventArgs e)
	{
		if (_ehNameChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehNameChanged.Invoke(args);
		}
	}

	protected virtual void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		if (_ehPaintAboveCellLayer != null)
		{
			object[] args = new object[2] { this, e };
			_ehPaintAboveCellLayer.Invoke(args);
		}
	}

	protected virtual void OnPaintBelowCellLayer(PaintEventArgs e)
	{
		if (_ehPaintBelowCellLayer != null)
		{
			object[] args = new object[2] { this, e };
			_ehPaintBelowCellLayer.Invoke(args);
		}
	}

	protected virtual void OnPaintCellLayer(PaintEventArgs e)
	{
		if (_ehPaintCellLayer != null)
		{
			object[] args = new object[2] { this, e };
			_ehPaintCellLayer.Invoke(args);
		}
	}

	protected virtual void OnParentChanged(EventArgs e)
	{
		if (_ehParentChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehParentChanged.Invoke(args);
		}
	}

	protected virtual void OnSelectedChanged(EventArgs e)
	{
		if (_ehSelectedChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehSelectedChanged.Invoke(args);
		}
	}

	protected virtual void OnSizeChanged(EventArgs e)
	{
		if (_ehSizeChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehSizeChanged.Invoke(args);
		}
	}

	protected virtual void OnTagChanged(EventArgs e)
	{
		if (_ehTagChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehTagChanged.Invoke(args);
		}
	}

	protected virtual void OnTextChanged(GfxCellTextChangedEventArgs e)
	{
		if (_ehTextChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehTextChanged.Invoke(args);
		}
	}

	protected virtual void OnVisibleChanged(EventArgs e)
	{
		if (_ehVisibleChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehVisibleChanged.Invoke(args);
		}
	}

	public Point PointToCanvas(Point point)
	{
		if (Control == null)
		{
			throw new InvalidOperationException("This cell is not associated with a control.");
		}
		return Control.PointToCanvas(this, point);
	}

	public Point PointToCell(Point point)
	{
		if (Control == null)
		{
			throw new InvalidOperationException("This cell is not associated with a control.");
		}
		return Control.PointToCell(this, point);
	}

	internal void RaiseCellAdded(GfxCellEventArgs e)
	{
		Invalidate();
		OnCellAdded(e);
	}

	internal void RaiseCellRemoved(GfxCellEventArgs e)
	{
		Invalidate();
		OnCellRemoved(e);
	}

	internal void RaiseClick(EventArgs e)
	{
		OnClick(e);
	}

	internal void RaiseDoubleClick(EventArgs e)
	{
		OnDoubleClick(e);
	}

	internal void RaiseEnter(EventArgs e)
	{
		Invalidate();
		OnEnter(e);
	}

	internal void RaiseGotFocus(EventArgs e)
	{
		OnGotFocus(e);
	}

	internal void RaiseKeyDown(KeyEventArgs e)
	{
		OnKeyDown(e);
	}

	internal void RaiseKeyPress(KeyPressEventArgs e)
	{
		OnKeyPress(e);
	}

	internal void RaiseKeyUp(KeyEventArgs e)
	{
		OnKeyUp(e);
	}

	internal void RaiseLeave(EventArgs e)
	{
		Invalidate();
		OnLeave(e);
	}

	internal void RaiseLostFocus(EventArgs e)
	{
		OnLostFocus(e);
	}

	internal void RaiseMouseDown(MouseEventArgs e)
	{
		OnMouseDown(e);
	}

	internal void RaiseMouseEnter(EventArgs e)
	{
		OnMouseEnter(e);
	}

	internal void RaiseMouseLeave(EventArgs e)
	{
		OnMouseLeave(e);
	}

	internal void RaiseMouseMove(MouseEventArgs e)
	{
		OnMouseMove(e);
	}

	internal void RaiseMouseUp(MouseEventArgs e)
	{
		OnMouseUp(e);
	}

	internal void RaisePaintAboveCellLayer(PaintEventArgs e)
	{
		OnPaintAboveCellLayer(e);
	}

	internal void RaisePaintBelowCellLayer(PaintEventArgs e)
	{
		OnPaintBelowCellLayer(e);
	}

	internal void RaisePaintCellLayer(PaintEventArgs e)
	{
		OnPaintCellLayer(e);
	}

	internal void RaiseSelectedChanged(EventArgs e)
	{
		Invalidate();
		OnSelectedChanged(e);
	}

	public Rectangle RectangleToCanvas(Rectangle rectangle)
	{
		if (Control == null)
		{
			throw new InvalidOperationException("This cell is not associated with a control.");
		}
		return Control.RectangleToCanvas(this, rectangle);
	}

	public Rectangle RectangleToCell(Rectangle rectangle)
	{
		if (Control == null)
		{
			throw new InvalidOperationException("This cell is not associated with a control.");
		}
		return Control.RectangleToCell(this, rectangle);
	}

	public void Refresh()
	{
		Invalidate();
		Update();
	}

	public void Update()
	{
		if (Control != null)
		{
			Control.Update();
		}
	}

	private object GetAttribute(object key)
	{
		object obj = _attributes[key];
		if (obj == null)
		{
			obj = DEFAULT_ATTRIBUTES[key];
		}
		return obj;
	}
}
