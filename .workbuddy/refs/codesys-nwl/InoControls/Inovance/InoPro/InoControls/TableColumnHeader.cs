using System;
using System.Collections;
using System.ComponentModel;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class TableColumnHeader : Component, ICloneable
{
	public delegate void PropertyChangedHandler(object sender, PropertyChangedEventArgs e);

	private bool _bNoEdit;

	private ITableCellEditor _defaultEditor;

	private ITableCellRenderer _defaultRenderer;

	private ITableCellEditor _editor;

	private WeakMulticastDelegate _ehPropertyChanged;

	private int _nWidth;

	private ITableCellRenderer _renderer;

	private IComparer _sorter;

	private SortOrder _sorting;

	private string _stText;

	private TableView _tableView;

	private HorizontalAlignment _textAlign;

	private object _value;

	private Container components;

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

	internal ITableCellEditor EffectiveEditor
	{
		get
		{
			if (NoEdit)
			{
				return null;
			}
			if (_editor == null)
			{
				return _defaultEditor;
			}
			return _editor;
		}
	}

	internal ITableCellRenderer EffectiveRenderer
	{
		get
		{
			if (_renderer == null)
			{
				return _defaultRenderer;
			}
			return _renderer;
		}
	}

	[Browsable(false)]
	public int Index
	{
		get
		{
			if (_tableView == null)
			{
				return -1;
			}
			return _tableView.Columns.IndexOf(this);
		}
	}

	[Category("Behavior")]
	[Description("If true, the column is not editable")]
	[DefaultValue(false)]
	public bool NoEdit
	{
		get
		{
			return _bNoEdit;
		}
		set
		{
			if (value != _bNoEdit)
			{
				_bNoEdit = value;
				OnPropertyChanged(new PropertyChangedEventArgs("NoEdit"));
			}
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
	public IComparer Sorter
	{
		get
		{
			return _sorter;
		}
		set
		{
			if (value != _sorter)
			{
				_sorter = value;
				OnPropertyChanged(new PropertyChangedEventArgs("Sorter"));
			}
		}
	}

	[Category("Behavior")]
	[Description("The sort order of this column header")]
	[DefaultValue(0)]
	public SortOrder Sorting
	{
		get
		{
			return _sorting;
		}
		set
		{
			if (value != _sorting)
			{
				_sorting = value;
				OnPropertyChanged(new PropertyChangedEventArgs("Sorting"));
			}
		}
	}

	[Browsable(false)]
	public TableView TableView => _tableView;

	[Category("Appearance")]
	[Description("The text displayed in the column header")]
	[DefaultValue("Column")]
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
				_stText = value;
				OnPropertyChanged(new PropertyChangedEventArgs("Text"));
			}
		}
	}

	[Category("Appearance")]
	[Description("The horizontal alignment of the text displayed in the column header")]
	[DefaultValue(0)]
	public HorizontalAlignment TextAlign
	{
		get
		{
			return _textAlign;
		}
		set
		{
			if (value != _textAlign)
			{
				_textAlign = value;
				_defaultRenderer = new StringTableCellRenderer(value);
				OnPropertyChanged(new PropertyChangedEventArgs("TextAlign"));
			}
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

	[Category("Appearance")]
	[Description("The width of the column")]
	[DefaultValue(90)]
	public int Width
	{
		get
		{
			return _nWidth;
		}
		set
		{
			if (value != _nWidth)
			{
				_nWidth = value;
				OnPropertyChanged(new PropertyChangedEventArgs("Width"));
			}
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

	public TableColumnHeader()
	{
		_stText = "Column";
		_nWidth = 90;
		_defaultRenderer = new StringTableCellRenderer(HorizontalAlignment.Left);
		_defaultEditor = new StringTableCellEditor();
		InitializeComponent();
	}

	public TableColumnHeader(IContainer container)
	{
		_stText = "Column";
		_nWidth = 90;
		_defaultRenderer = new StringTableCellRenderer(HorizontalAlignment.Left);
		_defaultEditor = new StringTableCellEditor();
		container.Add(this);
		InitializeComponent();
	}

	public object Clone()
	{
		return new TableColumnHeader
		{
			Text = Text,
			TextAlign = TextAlign,
			Width = Width,
			Value = ((Value is ICloneable) ? ((ICloneable)Value).Clone() : Value),
			Sorter = Sorter,
			Renderer = Renderer,
			Editor = Editor
		};
	}

	private void InitializeComponent()
	{
		components = new Container();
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
			throw new InvalidOperationException("This TableColumnHeader is already associated with another TableView.");
		}
		_tableView = tableView;
	}

	public void Sort()
	{
	}
}
