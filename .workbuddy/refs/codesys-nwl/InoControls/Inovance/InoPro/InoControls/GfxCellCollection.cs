using System;
using System.Collections;
using System.Collections.Generic;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class GfxCellCollection : IList<GfxCell>, ICollection<GfxCell>, IEnumerable<GfxCell>, IEnumerable
{
	private LList<GfxCell> _inner;

	private bool _modifiable;

	private GfxCell _owningCell;

	private GfxEdControl _owningControl;

	public int Count => _inner.Count;

	public bool IsReadOnly => !_modifiable;

	public GfxCell this[int index]
	{
		get
		{
			return _inner[index];
		}
		set
		{
			if (!_modifiable)
			{
				throw new InvalidOperationException("This collection is read-only.");
			}
			DetachCell(_inner[index]);
			AttachCell(value);
			_inner[index] = value;
		}
	}

	internal GfxCell OwningCell => _owningCell;

	internal GfxEdControl OwningControl => _owningControl;

	internal GfxCellCollection(GfxCell cell)
	{
		_inner = new LList<GfxCell>();
		if (cell == null)
		{
			throw new ArgumentNullException("cell");
		}
		_owningCell = cell;
		_modifiable = true;
	}

	internal GfxCellCollection(GfxEdControl control)
	{
		_inner = new LList<GfxCell>();
		if (control == null)
		{
			throw new ArgumentNullException("control");
		}
		_owningControl = control;
		_modifiable = true;
	}

	internal GfxCellCollection(ICollection<GfxCell> c)
	{
		_inner = new LList<GfxCell>();
		if (c == null)
		{
			throw new ArgumentNullException("c");
		}
		_modifiable = true;
		foreach (GfxCell item in c)
		{
			Add(item);
		}
		_modifiable = false;
	}

	public void Add(GfxCell item)
	{
		Insert(Count, item);
	}

	private void AttachCell(GfxCell cell)
	{
		if (cell != null)
		{
			if (_owningCell != null)
			{
				cell.Container = this;
				_owningCell.RaiseCellAdded(new GfxCellEventArgs(cell));
			}
			else if (_owningControl != null)
			{
				cell.Container = this;
				_owningControl.RaiseCellAdded(new GfxCellEventArgs(cell));
			}
		}
	}

	public void Clear()
	{
		while (Count > 0)
		{
			RemoveAt(0);
		}
	}

	public bool Contains(GfxCell item)
	{
		return _inner.Contains(item);
	}

	public void CopyTo(GfxCell[] array, int arrayIndex)
	{
		_inner.CopyTo(array, arrayIndex);
	}

	private void DetachCell(GfxCell cell)
	{
		if (cell != null)
		{
			if (_owningCell != null)
			{
				cell.Container = this;
				_owningCell.RaiseCellRemoved(new GfxCellEventArgs(cell));
			}
			else if (_owningControl != null)
			{
				cell.Container = this;
				_owningControl.RaiseCellRemoved(new GfxCellEventArgs(cell));
			}
		}
	}

	public IEnumerator<GfxCell> GetEnumerator()
	{
		return _inner.GetEnumerator();
	}

	public int IndexOf(GfxCell item)
	{
		return _inner.IndexOf(item);
	}

	public void Insert(int index, GfxCell item)
	{
		if (!_modifiable)
		{
			throw new InvalidOperationException("This collection is read-only.");
		}
		AttachCell(item);
		_inner.Insert(index, item);
	}

	public bool Remove(GfxCell item)
	{
		int num = IndexOf(item);
		if (num >= 0)
		{
			RemoveAt(num);
			return true;
		}
		return false;
	}

	public void RemoveAt(int index)
	{
		if (!_modifiable)
		{
			throw new InvalidOperationException("This collection is read-only.");
		}
		GfxCell cell = this[index];
		DetachCell(cell);
		_inner.RemoveAt(index);
	}

	IEnumerator IEnumerable.GetEnumerator()
	{
		return _inner.GetEnumerator();
	}
}
