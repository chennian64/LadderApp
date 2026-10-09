using System;
using System.ComponentModel;
using System.Drawing;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class TableCell : Component, ICloneable
{
	public delegate void PropertyChangedHandler(object sender, PropertyChangedEventArgs e);

	private Color _backColor;

	private bool _bNoEdit;

	private ITableCellEditor _editor;

	private WeakMulticastDelegate _ehPropertyChanged;

	private Font _font;

	private Color _foreColor;

	private ITableCellRenderer _renderer;

	private TableView _tableView;

	private object _tag;

	private object _value;

	private Container components;

	[Category("Appearance")]
	[Description("The background color of this table cell. The renderer might ignore this setting.")]
	[DefaultValue("SystemColors.Window")]
	public Color BackColor
	{
		get
		{
			return _backColor;
		}
		set
		{
			if (value != _backColor)
			{
				_backColor = value;
				OnPropertyChanged(new PropertyChangedEventArgs("BackColor"));
			}
		}
	}

	[Browsable(false)]
	public Rectangle Bounds
	{
		get
		{
			if (_tableView != null && _tableView.Cells.FindCell(this, out var nRow, out var nColumn))
			{
				return _tableView.GetCellBounds(nRow, nColumn);
			}
			return Rectangle.Empty;
		}
	}

	[Browsable(false)]
	public int Column
	{
		get
		{
			if (_tableView != null && _tableView.Cells.FindCell(this, out var _, out var nColumn))
			{
				return nColumn;
			}
			return -1;
		}
	}

	internal TableColumnHeader ColumnHeader
	{
		get
		{
			if (_tableView == null)
			{
				return null;
			}
			return _tableView.Columns[Column];
		}
	}

	public ITableCellEditor Editor
	{
		get
		{
			return _editor;
		}
		set
		{
			if (value != _editor)
			{
				_editor = value;
				OnPropertyChanged(new PropertyChangedEventArgs("Editor"));
			}
		}
	}

	[Browsable(false)]
	internal ITableCellEditor EffectiveEditor
	{
		get
		{
			if (NoEdit)
			{
				return null;
			}
			TableColumnHeader columnHeader = ColumnHeader;
			if (columnHeader == null || columnHeader.NoEdit)
			{
				return null;
			}
			if (_editor == null)
			{
				return columnHeader.EffectiveEditor;
			}
			return _editor;
		}
	}

	internal ITableCellRenderer EffectiveRenderer
	{
		get
		{
			if (_renderer != null)
			{
				return _renderer;
			}
			return ColumnHeader?.EffectiveRenderer;
		}
	}

	[Browsable(false)]
	public bool Focused
	{
		get
		{
			if (_tableView != null && _tableView.Cells.FindCell(this, out var nRow, out var nColumn))
			{
				return _tableView.IsFocused(nRow, nColumn);
			}
			return false;
		}
	}

	[Category("Appearance")]
	[Description("The font of this table cell. The renderer might ignore this setting.")]
	[DefaultValue(null)]
	public Font Font
	{
		get
		{
			return _font;
		}
		set
		{
			if (value != _font)
			{
				_font = value;
				OnPropertyChanged(new PropertyChangedEventArgs("Font"));
			}
		}
	}

	[Category("Appearance")]
	[Description("The foreground color of this table cell. The renderer might ignore this setting.")]
	[DefaultValue("SystemColors.WindowText")]
	public Color ForeColor
	{
		get
		{
			return _foreColor;
		}
		set
		{
			if (value != _foreColor)
			{
				_foreColor = value;
				OnPropertyChanged(new PropertyChangedEventArgs("ForeColor"));
			}
		}
	}

	public bool NoEdit
	{
		get
		{
			return _bNoEdit;
		}
		set
		{
			_bNoEdit = value;
		}
	}

	public ITableCellRenderer Renderer
	{
		get
		{
			return _renderer;
		}
		set
		{
			if (value != _renderer)
			{
				_renderer = value;
				OnPropertyChanged(new PropertyChangedEventArgs("Renderer"));
			}
		}
	}

	[Browsable(false)]
	public int Row
	{
		get
		{
			if (_tableView != null && _tableView.Cells.FindCell(this, out var nRow, out var _))
			{
				return nRow;
			}
			return -1;
		}
	}

	[Browsable(false)]
	public bool Selected
	{
		get
		{
			if (_tableView != null && _tableView.Cells.FindCell(this, out var nRow, out var nColumn))
			{
				return _tableView.IsSelected(nRow, nColumn);
			}
			return false;
		}
	}

	[Browsable(false)]
	public TableView TableView => _tableView;

	[Browsable(false)]
	public object Tag
	{
		get
		{
			return _tag;
		}
		set
		{
			_tag = value;
			OnPropertyChanged(new PropertyChangedEventArgs("Tag"));
		}
	}

	[Browsable(false)]
	public object Value
	{
		get
		{
			return _value;
		}
		set
		{
			_value = value;
			OnPropertyChanged(new PropertyChangedEventArgs("Value"));
		}
	}

	public event PropertyChangedHandler PropertyChanged
	{
		add
		{
			_ehPropertyChanged = WeakMulticastDelegate.CombineUnique(_ehPropertyChanged, value);
		}
		remove
		{
			_ehPropertyChanged = WeakMulticastDelegate.Remove(_ehPropertyChanged, value);
		}
	}

	public TableCell()
	{
		_foreColor = SystemColors.WindowText;
		_backColor = SystemColors.Window;
		InitializeComponent();
	}

	public TableCell(IContainer container)
	{
		_foreColor = SystemColors.WindowText;
		_backColor = SystemColors.Window;
		container.Add(this);
		InitializeComponent();
	}

	public bool BeginEdit()
	{
		if (_tableView != null && _tableView.Cells.FindCell(this, out var nRow, out var nColumn))
		{
			return _tableView.BeginEdit(nRow, nColumn);
		}
		return false;
	}

	public object Clone()
	{
		return new TableCell
		{
			Value = ((Value is ICloneable) ? ((ICloneable)Value).Clone() : Value),
			Tag = ((Tag is ICloneable) ? ((ICloneable)Tag).Clone() : Tag)
		};
	}

	public void EnsureVisible()
	{
		if (_tableView != null && _tableView.Cells.FindCell(this, out var nRow, out var nColumn))
		{
			_tableView.EnsureVisible(nRow, nColumn);
		}
	}

	private void InitializeComponent()
	{
		components = new Container();
	}

	public void Invalidate()
	{
		if (_tableView != null && _tableView.Cells.FindCell(this, out var nRow, out var nColumn))
		{
			_tableView.Invalidate(nRow, nColumn);
		}
	}

	protected virtual void OnPropertyChanged(PropertyChangedEventArgs e)
	{
		if (_ehPropertyChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehPropertyChanged.Invoke(args);
		}
	}

	internal void SetTableView(TableView tableView)
	{
		if (_tableView != null && tableView != null)
		{
			throw new InvalidOperationException("This TableCell is already associated with another TableView.");
		}
		_tableView = tableView;
	}
}
