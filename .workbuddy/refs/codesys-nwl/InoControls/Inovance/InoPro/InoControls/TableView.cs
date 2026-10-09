using System;
using System.ComponentModel;
using System.ComponentModel.Design;
using System.Drawing;
using System.Drawing.Design;
using System.Windows.Forms;
using Inovance.InoPro.InoControls.Collections;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class TableView : UserControl, IMessageFilter
{
	public delegate void AfterCellEditHandler(object sender, CellEditEventArgs e);

	public delegate void BeforeCellEditHandler(object sender, CellEditEventArgs e);

	public delegate void CellValueChangedHandler(object sender, CellValueChangedEventArgs e);

	public delegate void ContextMenuHandler(object sender, TableViewExContextMenuEventArgs e);

	public delegate void PropertyChangedHandler(object sender, PropertyChangedEventArgs e);

	private TableCellMatrix _cells = new TableCellMatrix();

	private TableColumnHeaderCollection _columns = new TableColumnHeaderCollection();

	private Control _editControl;

	private WeakMulticastDelegate _ehAfterCellEdit;

	private WeakMulticastDelegate _ehBeforeCellEdit;

	private WeakMulticastDelegate _ehCellValueChanged;

	private WeakMulticastDelegate _ehContextMenuTrigger;

	private WeakMulticastDelegate _ehPropertyChanged;

	private WeakMulticastDelegate _ehSelectedIndexChanged;

	private ListViewEx _listViewEx;

	private int _nEditingColumn = -1;

	private int _nEditingRow = -1;

	public override Color BackColor
	{
		get
		{
			return base.BackColor;
		}
		set
		{
			if (value != BackColor)
			{
				base.BackColor = value;
				_listViewEx.BackColor = value;
				OnPropertyChanged(new PropertyChangedEventArgs("BackColor"));
			}
		}
	}

	public override Image BackgroundImage
	{
		get
		{
			return base.BackgroundImage;
		}
		set
		{
			if (value != BackgroundImage)
			{
				base.BackgroundImage = value;
				_listViewEx.BackgroundImage = value;
				OnPropertyChanged(new PropertyChangedEventArgs("BackgroundImage"));
			}
		}
	}

	[Category("Appearance")]
	[Description("Border style of the control")]
	[DefaultValue(2)]
	public new BorderStyle BorderStyle
	{
		get
		{
			return _listViewEx.BorderStyle;
		}
		set
		{
			if (value != _listViewEx.BorderStyle)
			{
				_listViewEx.BorderStyle = value;
				OnPropertyChanged(new PropertyChangedEventArgs("BorderStyle"));
			}
		}
	}

	[Browsable(false)]
	public TableCellMatrix Cells => _cells;

	[Category("Behavior")]
	[Description("The collection of all column headers that appear in the control")]
	[Editor(typeof(CollectionEditor), typeof(UITypeEditor))]
	[DesignerSerializationVisibility(DesignerSerializationVisibility.Content)]
	public TableColumnHeaderCollection Columns => _columns;

	public TableCell FocusedCell => _listViewEx.FocusedCell;

	[Category("Appearance")]
	[Description("Whether grid lines appear between the rows and columns containing the cells in the control")]
	[DefaultValue(false)]
	public bool GridLines
	{
		get
		{
			return _listViewEx.GridLines;
		}
		set
		{
			if (value != _listViewEx.GridLines)
			{
				_listViewEx.GridLines = value;
				OnPropertyChanged(new PropertyChangedEventArgs("GridLines"));
			}
		}
	}

	[Category("Behavior")]
	[Description("The column header style")]
	[DefaultValue(2)]
	public ColumnHeaderStyle HeaderStyle
	{
		get
		{
			return _listViewEx.HeaderStyle;
		}
		set
		{
			if (value != _listViewEx.HeaderStyle)
			{
				_listViewEx.HeaderStyle = value;
				OnPropertyChanged(new PropertyChangedEventArgs("HeaderStyle"));
			}
		}
	}

	[Category("Behavior")]
	[Description("Whether the selected item in the control remains highlighted when the control loses focus")]
	[DefaultValue(true)]
	public bool HideSelection
	{
		get
		{
			return _listViewEx.HideSelection;
		}
		set
		{
			if (value != _listViewEx.HideSelection)
			{
				_listViewEx.HideSelection = value;
				OnPropertyChanged(new PropertyChangedEventArgs("HideSelection"));
			}
		}
	}

	[Category("Behavior")]
	[Description("Whether multiple rows can be selected")]
	[DefaultValue(true)]
	public bool MultiSelect
	{
		get
		{
			return _listViewEx.MultiSelect;
		}
		set
		{
			if (value != _listViewEx.MultiSelect)
			{
				_listViewEx.MultiSelect = value;
				OnPropertyChanged(new PropertyChangedEventArgs("MultiSelect"));
			}
		}
	}

	public int[] SelectedRows
	{
		get
		{
			return _listViewEx.SelectedRows;
		}
		set
		{
			_listViewEx.SelectedRows = value;
		}
	}

	public event AfterCellEditHandler AfterCellEdit
	{
		add
		{
			_ehAfterCellEdit = WeakMulticastDelegate.CombineUnique(_ehAfterCellEdit, value);
		}
		remove
		{
			_ehAfterCellEdit = WeakMulticastDelegate.Remove(_ehAfterCellEdit, value);
		}
	}

	public event BeforeCellEditHandler BeforeCellEdit
	{
		add
		{
			_ehBeforeCellEdit = WeakMulticastDelegate.CombineUnique(_ehBeforeCellEdit, value);
		}
		remove
		{
			_ehBeforeCellEdit = WeakMulticastDelegate.Remove(_ehBeforeCellEdit, value);
		}
	}

	public event CellValueChangedHandler CellValueChanged
	{
		add
		{
			_ehCellValueChanged = WeakMulticastDelegate.CombineUnique(_ehCellValueChanged, value);
		}
		remove
		{
			_ehCellValueChanged = WeakMulticastDelegate.Remove(_ehCellValueChanged, value);
		}
	}

	public event ContextMenuHandler ContextMenuTrigger
	{
		add
		{
			_ehContextMenuTrigger = WeakMulticastDelegate.CombineUnique(_ehContextMenuTrigger, value);
		}
		remove
		{
			_ehContextMenuTrigger = WeakMulticastDelegate.Remove(_ehContextMenuTrigger, value);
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

	public event EventHandler SelectedIndexChanged
	{
		add
		{
			_ehSelectedIndexChanged = WeakMulticastDelegate.CombineUnique(_ehSelectedIndexChanged, value);
		}
		remove
		{
			_ehSelectedIndexChanged = WeakMulticastDelegate.Remove(_ehSelectedIndexChanged, value);
		}
	}

	public TableView()
	{
		InitializeComponent();
		_listViewEx.SetTableView(this);
		BackColor = _listViewEx.BackColor;
		BackgroundImage = _listViewEx.BackgroundImage;
		_columns.Clearing += OnColumnsClearing;
		_columns.Inserted += OnColumnsInserted;
		_columns.Removed += OnColumnsRemoved;
		_cells.Changed += OnCellsChanged;
		_cells.Inserted += OnCellsInserted;
		_cells.Removed += OnCellsRemoved;
		_listViewEx.SelectedIndexChanged += _listViewEx_SelectedIndexChanged;
	}

	private void _listViewEx_SelectedIndexChanged(object sender, EventArgs e)
	{
		if (_ehSelectedIndexChanged != null)
		{
			object[] args = new object[2] { sender, e };
			_ehSelectedIndexChanged.Invoke(args);
		}
	}

	public bool AllowOneClickEdit(int nRow, int nColumn)
	{
		TableCell tableCell = Cells[nRow, nColumn];
		if (tableCell == null)
		{
			return false;
		}
		return tableCell.EffectiveEditor?.OneClickEdit ?? false;
	}

	private void AttachCell(int nRow, int nColumn, TableCell cell)
	{
		cell.SetTableView(this);
		cell.PropertyChanged += OnCellPropertyChanged;
	}

	private void AttachColumnHeader(int nIndex, TableColumnHeader column)
	{
		column.SetTableView(this);
		column.PropertyChanged += OnColumnHeaderPropertyChanged;
		_listViewEx.Columns.Insert(nIndex, column.Text, column.Width, column.TextAlign);
		_cells.InsertColumn(nIndex);
	}

	public bool BeginEdit(int nRow, int nColumn)
	{
		EndEdit(bCancel: false);
		if (Cells[nRow, nColumn].NoEdit)
		{
			return false;
		}
		TableCell tableCell = _cells[nRow, nColumn];
		ITableCellEditor effectiveEditor = tableCell.EffectiveEditor;
		if (effectiveEditor == null)
		{
			return false;
		}
		CellEditEventArgs cellEditEventArgs = new CellEditEventArgs(tableCell, tableCell.Value);
		OnBeforeCellEdit(cellEditEventArgs);
		if (cellEditEventArgs.CancelEdit)
		{
			return false;
		}
		bool bEditComplete = false;
		Control control = effectiveEditor.BeginEdit(this, nRow, nColumn, ref bEditComplete);
		if (control == null)
		{
			return false;
		}
		_editControl = control;
		_nEditingRow = nRow;
		_nEditingColumn = nColumn;
		_editControl.Visible = true;
		_listViewEx.Controls.Add(_editControl);
		_editControl.Bounds = GetCellBounds(nRow, nColumn);
		_editControl.Focus();
		if (bEditComplete)
		{
			EndEdit(bCancel: false);
			return false;
		}
		return true;
	}

	public void BeginUpdate()
	{
		_listViewEx.BeginUpdate();
	}

	private void DetachCell(int nRow, int nColumn, TableCell cell)
	{
		cell.SetTableView(null);
		cell.PropertyChanged -= OnCellPropertyChanged;
	}

	private void DetachColumnHeader(int nIndex, TableColumnHeader column)
	{
		column.PropertyChanged -= OnColumnHeaderPropertyChanged;
		column.SetTableView(null);
		_listViewEx.Columns.RemoveAt(nIndex);
		_cells.RemoveColumn(nIndex);
	}

	public void EndEdit(bool bCancel)
	{
		if (_editControl == null)
		{
			return;
		}
		CellEditEventArgs cellEditEventArgs = null;
		TableCell tableCell = _cells[_nEditingRow, _nEditingColumn];
		ITableCellEditor effectiveEditor = tableCell.EffectiveEditor;
		if (effectiveEditor != null)
		{
			if (!bCancel)
			{
				try
				{
					object newValue = effectiveEditor.AcceptEdit(this, _nEditingRow, _nEditingColumn, _editControl);
					cellEditEventArgs = new CellEditEventArgs(tableCell, newValue);
				}
				catch (Exception ex)
				{
					int nEditingRow = _nEditingRow;
					int nEditingColumn = _nEditingColumn;
					EndEdit(bCancel: true);
					MessageBox.Show(this, ex.Message);
					BeginEdit(nEditingRow, nEditingColumn);
					return;
				}
			}
			else
			{
				cellEditEventArgs = new CellEditEventArgs(tableCell, null);
			}
		}
		else
		{
			cellEditEventArgs = new CellEditEventArgs(tableCell, null);
		}
		_listViewEx.Focus();
		_listViewEx.Controls.Remove(_editControl);
		_editControl = null;
		_nEditingRow = -1;
		_nEditingColumn = -1;
		OnAfterCellEdit(cellEditEventArgs);
		if (!bCancel && !cellEditEventArgs.CancelEdit && cellEditEventArgs.Value != null)
		{
			tableCell.Value = cellEditEventArgs.Value;
		}
	}

	public void EndUpdate()
	{
		_listViewEx.EndUpdate();
	}

	public void EnsureVisible(int nRow, int nColumn)
	{
		_listViewEx.ScrollToCell(nRow, nColumn);
	}

	public bool GetCellAt(int x, int y, out int nRow, out int nColumn)
	{
		ListViewItem itemAt = _listViewEx.GetItemAt(x, y);
		if (itemAt != null)
		{
			nRow = itemAt.Index;
			for (int i = 0; i < _columns.Count; i++)
			{
				if (GetCellBounds(nRow, i).Contains(x, y))
				{
					nColumn = i;
					return true;
				}
			}
		}
		nRow = -1;
		nColumn = -1;
		return false;
	}

	public Rectangle GetCellBounds(int nRow, int nColumn)
	{
		Rectangle itemRect = _listViewEx.GetItemRect(nRow);
		itemRect.Width = _columns[nColumn].Width;
		for (int i = 0; i < nColumn; i++)
		{
			itemRect.X += _columns[i].Width;
		}
		return itemRect;
	}

	private void InitializeComponent()
	{
		this._listViewEx = new Inovance.InoPro.InoControls.ListViewEx();
		base.SuspendLayout();
		this._listViewEx.Dock = System.Windows.Forms.DockStyle.Fill;
		this._listViewEx.FullRowSelect = true;
		this._listViewEx.Name = "_listViewEx";
		this._listViewEx.Size = new System.Drawing.Size(320, 240);
		this._listViewEx.TabIndex = 0;
		this._listViewEx.View = System.Windows.Forms.View.Details;
		this._listViewEx.MouseUp += new System.Windows.Forms.MouseEventHandler(OnListViewEx_MouseUp);
		this._listViewEx.KeyUp += new System.Windows.Forms.KeyEventHandler(OnListViewEx_KeyUp);
		System.Windows.Forms.Control[] controls = new System.Windows.Forms.Control[1] { this._listViewEx };
		base.Controls.AddRange(controls);
		base.Name = "TableView";
		base.Size = new System.Drawing.Size(320, 240);
		base.ResumeLayout(false);
	}

	public void Invalidate(int nRow, int nColumn)
	{
		Rectangle cellBounds = GetCellBounds(nRow, nColumn);
		_listViewEx.Invalidate(cellBounds);
	}

	public bool IsFocused(int nRow, int nColumn)
	{
		return _listViewEx.IsFocused(nRow, nColumn);
	}

	public bool IsSelected(int nRow, int nColumn)
	{
		return _listViewEx.IsSelected(nRow, nColumn);
	}

	protected virtual void OnAfterCellEdit(CellEditEventArgs e)
	{
		if (_ehAfterCellEdit != null)
		{
			object[] args = new object[2] { this, e };
			_ehAfterCellEdit.Invoke(args);
		}
	}

	protected virtual void OnBeforeCellEdit(CellEditEventArgs e)
	{
		if (_ehBeforeCellEdit != null)
		{
			object[] args = new object[2] { this, e };
			_ehBeforeCellEdit.Invoke(args);
		}
	}

	protected virtual void OnCellPropertyChanged(object sender, PropertyChangedEventArgs e)
	{
		TableCell tableCell = sender as TableCell;
		if (e.PropertyName.Equals("Value") && tableCell != null && _ehCellValueChanged != null)
		{
			object[] args = new object[2]
			{
				this,
				new CellValueChangedEventArgs(tableCell)
			};
			_ehCellValueChanged.Invoke(args);
		}
	}

	private void OnCellsChanged(int nRow, int nColumn, TableCell oldCell, TableCell newCell)
	{
		if (oldCell != null)
		{
			DetachCell(nRow, nColumn, oldCell);
		}
		if (newCell != null)
		{
			AttachCell(nRow, nColumn, newCell);
		}
	}

	private void OnCellsInserted(int nRow)
	{
		ListViewItem item = new ListViewItem(new string[_columns.Count]);
		_listViewEx.Items.Insert(nRow, item);
	}

	private void OnCellsRemoved(int nRow, TableCell[] cells)
	{
		for (int num = _columns.Count - 1; num >= 0; num--)
		{
			if (cells[num] != null)
			{
				DetachCell(nRow, num, cells[num]);
			}
		}
		_listViewEx.Items.RemoveAt(nRow);
	}

	private void OnColumnHeaderPropertyChanged(object sender, PropertyChangedEventArgs e)
	{
		TableColumnHeader tableColumnHeader = (TableColumnHeader)sender;
		ColumnHeader columnHeader = _listViewEx.Columns[tableColumnHeader.Index];
		columnHeader.Text = tableColumnHeader.Text;
		columnHeader.TextAlign = tableColumnHeader.TextAlign;
		columnHeader.Width = tableColumnHeader.Width;
	}

	private void OnColumnsClearing()
	{
		for (int num = _cells.RowCount - 1; num >= 0; num--)
		{
			for (int num2 = _columns.Count - 1; num2 >= 0; num2--)
			{
				TableCell tableCell = _cells[num, num2];
				if (tableCell != null)
				{
					DetachCell(num, num2, tableCell);
				}
			}
		}
		for (int num3 = _columns.Count - 1; num3 >= 0; num3--)
		{
			DetachColumnHeader(num3, _columns[num3]);
		}
	}

	private void OnColumnsInserted(int nIndex, object value)
	{
		AttachColumnHeader(nIndex, (TableColumnHeader)value);
	}

	private void OnColumnsRemoved(int nIndex, object value)
	{
		for (int num = _cells.RowCount - 1; num >= 0; num--)
		{
			TableCell tableCell = _cells[num, nIndex];
			if (tableCell != null)
			{
				DetachCell(num, nIndex, tableCell);
			}
		}
		DetachColumnHeader(nIndex, (TableColumnHeader)value);
	}

	protected virtual void OnContextMenuTrigger(TableViewExContextMenuEventArgs e)
	{
		if (_ehContextMenuTrigger != null)
		{
			object[] args = new object[2] { this, e };
			_ehContextMenuTrigger.Invoke(args);
		}
	}

	private void OnListViewEx_KeyUp(object sender, KeyEventArgs e)
	{
		if (e.KeyData == Keys.Apps)
		{
			TableCell focusedCell = _listViewEx.FocusedCell;
			if (focusedCell != null)
			{
				Point location = focusedCell.Bounds.Location;
				location.Offset(focusedCell.Bounds.Width / 2, focusedCell.Bounds.Height / 2);
				OnContextMenuTrigger(new TableViewExContextMenuEventArgs(location, focusedCell));
			}
		}
	}

	private void OnListViewEx_MouseUp(object sender, MouseEventArgs e)
	{
		if (e.Button == MouseButtons.Right && Control.ModifierKeys == Keys.None)
		{
			TableCell cell = null;
			if (GetCellAt(e.X, e.Y, out var nRow, out var nColumn))
			{
				cell = Cells[nRow, nColumn];
			}
			Point position = new Point(e.X, e.Y);
			OnContextMenuTrigger(new TableViewExContextMenuEventArgs(position, cell));
		}
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
		Application.AddMessageFilter(this);
	}

	protected virtual void OnPropertyChanged(PropertyChangedEventArgs e)
	{
		if (_ehPropertyChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehPropertyChanged.Invoke(args);
		}
	}

	public bool PreFilterMessage(ref Message m)
	{
		if (m.Msg == 256 && !base.IsDisposed && m.HWnd == base.Handle && _editControl != null)
		{
			switch ((Keys)((int)m.WParam.ToInt64() & 0xFFFF))
			{
			case Keys.Return:
				EndEdit(bCancel: false);
				return true;
			case Keys.Escape:
				EndEdit(bCancel: true);
				return true;
			}
		}
		return false;
	}

	public void SelectRow(int nRow)
	{
		SelectedRows = new int[1] { nRow };
	}

	internal void UpdateColumnHeaderWidths()
	{
		for (int i = 0; i < _columns.Count; i++)
		{
			ColumnHeader columnHeader = _listViewEx.Columns[i];
			_columns[i].Width = columnHeader.Width;
		}
	}
}
