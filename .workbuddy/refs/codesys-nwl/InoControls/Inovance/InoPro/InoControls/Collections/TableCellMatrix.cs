using System.Collections;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls.Collections;

public class TableCellMatrix : IEnumerable
{
	public delegate void ChangeHandler(int nRow, int nColumn, TableCell oldCell, TableCell newCell);

	public delegate void InsertHandler(int nRow);

	public delegate void RemoveHandler(int nRow, TableCell[] cells);

	private WeakMulticastDelegate _ehChanged;

	private WeakMulticastDelegate _ehChanging;

	private WeakMulticastDelegate _ehInserted;

	private WeakMulticastDelegate _ehInserting;

	private WeakMulticastDelegate _ehRemoved;

	private WeakMulticastDelegate _ehRemoving;

	private int _nColumnCount;

	private ArrayList _rows = new ArrayList();

	public TableCell this[int nRow, int nColumn]
	{
		get
		{
			return (TableCell)((ArrayList)_rows[nRow])[nColumn];
		}
		set
		{
			TableCell tableCell = this[nRow, nColumn];
			if (value != tableCell)
			{
				OnChanging(nRow, nColumn, tableCell, value);
				((ArrayList)_rows[nRow])[nColumn] = value;
				OnChanged(nRow, nColumn, tableCell, value);
			}
		}
	}

	public int RowCount => _rows.Count;

	public event ChangeHandler Changed
	{
		add
		{
			_ehChanged = WeakMulticastDelegate.CombineUnique(_ehChanged, value);
		}
		remove
		{
			_ehChanged = WeakMulticastDelegate.Remove(_ehChanged, value);
		}
	}

	public event ChangeHandler Changing
	{
		add
		{
			_ehChanging = WeakMulticastDelegate.CombineUnique(_ehChanging, value);
		}
		remove
		{
			_ehChanging = WeakMulticastDelegate.Remove(_ehChanging, value);
		}
	}

	public event InsertHandler Inserted
	{
		add
		{
			_ehInserted = WeakMulticastDelegate.CombineUnique(_ehInserted, value);
		}
		remove
		{
			_ehInserted = WeakMulticastDelegate.Remove(_ehInserted, value);
		}
	}

	public event InsertHandler Inserting
	{
		add
		{
			_ehInserting = WeakMulticastDelegate.CombineUnique(_ehInserting, value);
		}
		remove
		{
			_ehInserting = WeakMulticastDelegate.Remove(_ehInserting, value);
		}
	}

	public event RemoveHandler Removed
	{
		add
		{
			_ehRemoved = WeakMulticastDelegate.CombineUnique(_ehRemoved, value);
		}
		remove
		{
			_ehRemoved = WeakMulticastDelegate.Remove(_ehRemoved, value);
		}
	}

	public event RemoveHandler Removing
	{
		add
		{
			_ehRemoving = WeakMulticastDelegate.CombineUnique(_ehRemoving, value);
		}
		remove
		{
			_ehRemoving = WeakMulticastDelegate.Remove(_ehRemoving, value);
		}
	}

	internal int AddColumn()
	{
		foreach (ArrayList row in _rows)
		{
			row.Add(null);
		}
		_nColumnCount++;
		return _nColumnCount;
	}

	public int AddRow()
	{
		ArrayList value = new ArrayList(new TableCell[_nColumnCount]);
		int count = _rows.Count;
		OnInserting(count);
		_rows.Add(value);
		OnInserted(count);
		return count;
	}

	public void Clear()
	{
		while (_rows.Count > 0)
		{
			RemoveRow(_rows.Count - 1);
		}
	}

	public bool FindCell(TableCell cell, out int nRow, out int nColumn)
	{
		for (int i = 0; i < _rows.Count; i++)
		{
			for (int j = 0; j < _nColumnCount; j++)
			{
				if (this[i, j] == cell)
				{
					nRow = i;
					nColumn = j;
					return true;
				}
			}
		}
		nRow = -1;
		nColumn = -1;
		return false;
	}

	public IEnumerator GetEnumerator()
	{
		ArrayList arrayList = new ArrayList();
		IEnumerator enumerator = _rows.GetEnumerator();
		while (enumerator.MoveNext())
		{
			foreach (TableCell item in (ArrayList)enumerator.Current)
			{
				if (item != null)
				{
					arrayList.Add(item);
				}
			}
		}
		return arrayList.GetEnumerator();
	}

	internal void InsertColumn(int nColumn)
	{
		IEnumerator enumerator = _rows.GetEnumerator();
		while (enumerator.MoveNext())
		{
			((ArrayList)enumerator.Current).Insert(nColumn, null);
		}
		_nColumnCount++;
	}

	public void InsertRow(int nRow)
	{
		ArrayList value = new ArrayList(new TableCell[_nColumnCount]);
		OnInserting(nRow);
		_rows.Insert(nRow, value);
		OnInserted(nRow);
	}

	protected virtual void OnChanged(int nRow, int nColumn, TableCell oldCell, TableCell newCell)
	{
		if (_ehChanged != null)
		{
			object[] args = new object[4] { nRow, nColumn, oldCell, newCell };
			_ehChanged.Invoke(args);
		}
	}

	protected virtual void OnChanging(int nRow, int nColumn, TableCell oldCell, TableCell newCell)
	{
		if (_ehChanging != null)
		{
			object[] args = new object[4] { nRow, nColumn, oldCell, newCell };
			_ehChanging.Invoke(args);
		}
	}

	protected virtual void OnInserted(int nRow)
	{
		if (_ehInserted != null)
		{
			object[] args = new object[1] { nRow };
			_ehInserted.Invoke(args);
		}
	}

	protected virtual void OnInserting(int nRow)
	{
		if (_ehInserting != null)
		{
			object[] args = new object[1] { nRow };
			_ehInserting.Invoke(args);
		}
	}

	protected virtual void OnRemoved(int nRow, TableCell[] cells)
	{
		if (_ehRemoved != null)
		{
			object[] args = new object[2] { nRow, cells };
			_ehRemoved.Invoke(args);
		}
	}

	protected virtual void OnRemoving(int nRow, TableCell[] cells)
	{
		if (_ehRemoving != null)
		{
			object[] args = new object[2] { nRow, cells };
			_ehRemoving.Invoke(args);
		}
	}

	internal void RemoveColumn(int nColumn)
	{
		IEnumerator enumerator = _rows.GetEnumerator();
		while (enumerator.MoveNext())
		{
			((ArrayList)enumerator.Current).RemoveAt(nColumn);
		}
		_nColumnCount--;
	}

	public void RemoveRow(int nRow)
	{
		TableCell[] array = new TableCell[_nColumnCount];
		for (int i = 0; i < _nColumnCount; i++)
		{
			array[i] = this[nRow, i];
		}
		OnRemoving(nRow, array);
		_rows.RemoveAt(nRow);
		OnRemoved(nRow, array);
	}
}
