using System;
using System.Collections;
using System.Collections.Generic;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls.Collections;

public class TreeTableViewNodeCollection : IList, ICollection, IEnumerable, IEnumerable<TreeTableViewNode>
{
	private WeakMulticastDelegate _ehCleared;

	private WeakMulticastDelegate _ehInserted;

	private WeakMulticastDelegate _ehRemoved;

	private WeakMulticastDelegate _ehReplaced;

	protected ArrayList _list;

	private TreeTableViewNode _owningNode;

	private TreeTableView _owningView;

	public virtual int Count => _list.Count;

	public virtual bool IsFixedSize => false;

	public virtual bool IsReadOnly => false;

	public virtual bool IsSynchronized => false;

	public virtual TreeTableViewNode this[int nIndex]
	{
		get
		{
			return (TreeTableViewNode)_list[nIndex];
		}
		set
		{
			if (IsReadOnly)
			{
				throw new NotSupportedException("The collection is read-only.");
			}
			TreeTableViewNode oldNode = this[nIndex];
			_list[nIndex] = value;
			OnReplaced(new TreeTableViewNodeCollectionEventArgs(nIndex, value, oldNode));
		}
	}

	internal TreeTableViewNode OwningNode => _owningNode;

	internal TreeTableView OwningView
	{
		get
		{
			if (_owningView != null)
			{
				return _owningView;
			}
			if (_owningNode != null)
			{
				return _owningNode.View;
			}
			return null;
		}
	}

	public virtual object SyncRoot => null;

	object IList.this[int nIndex]
	{
		get
		{
			return this[nIndex];
		}
		set
		{
			this[nIndex] = (TreeTableViewNode)value;
		}
	}

	public event TreeTableViewNodeCollectionEventHandler Cleared
	{
		add
		{
			_ehCleared = WeakMulticastDelegate.CombineUnique(_ehCleared, value);
		}
		remove
		{
			_ehCleared = WeakMulticastDelegate.Remove(_ehCleared, value);
		}
	}

	public event TreeTableViewNodeCollectionEventHandler Inserted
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

	public event TreeTableViewNodeCollectionEventHandler Removed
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

	public event TreeTableViewNodeCollectionEventHandler Replaced
	{
		add
		{
			_ehReplaced = WeakMulticastDelegate.CombineUnique(_ehReplaced, value);
		}
		remove
		{
			_ehReplaced = WeakMulticastDelegate.Remove(_ehReplaced, value);
		}
	}

	public TreeTableViewNodeCollection()
	{
		_list = new ArrayList();
	}

	internal TreeTableViewNodeCollection(TreeTableView owningView)
	{
		_list = new ArrayList();
		_owningView = owningView;
	}

	internal TreeTableViewNodeCollection(TreeTableViewNode owningNode)
	{
		_list = new ArrayList();
		_owningNode = owningNode;
	}

	public virtual int Add(TreeTableViewNode node)
	{
		if (IsReadOnly)
		{
			throw new NotSupportedException("The collection is read-only.");
		}
		int num = _list.Add(node);
		OnInserted(new TreeTableViewNodeCollectionEventArgs(num, node));
		return num;
	}

	public virtual void AddRange(TreeTableViewNode[] nodes)
	{
		if (IsReadOnly)
		{
			throw new NotSupportedException("The collection is read-only.");
		}
		if (nodes != null)
		{
			foreach (TreeTableViewNode node in nodes)
			{
				Add(node);
			}
		}
	}

	public virtual void Clear()
	{
		if (IsReadOnly)
		{
			throw new NotSupportedException("The collection is read-only.");
		}
		TreeTableViewNode[] array = new TreeTableViewNode[_list.Count];
		_list.CopyTo(array);
		TreeTableViewNodeCollectionEventArgs e = new TreeTableViewNodeCollectionEventArgs(new int[_list.Count], array);
		_list.Clear();
		OnCleared(e);
	}

	public virtual bool Contains(TreeTableViewNode node)
	{
		return _list.Contains(node);
	}

	public virtual void CopyTo(Array dest, int nIndex)
	{
		_list.CopyTo(dest, nIndex);
	}

	public virtual IEnumerator GetEnumerator()
	{
		return _list.GetEnumerator();
	}

	public virtual int IndexOf(TreeTableViewNode node)
	{
		return _list.IndexOf(node);
	}

	public virtual void Insert(int nIndex, TreeTableViewNode node)
	{
		if (IsReadOnly)
		{
			throw new NotSupportedException("The collection is read-only.");
		}
		_list.Insert(nIndex, node);
		OnInserted(new TreeTableViewNodeCollectionEventArgs(nIndex, node));
	}

	public virtual void InsertRange(int nIndex, IEnumerable<TreeTableViewNode> nodes)
	{
		if (IsReadOnly)
		{
			throw new NotSupportedException("The collection is read-only.");
		}
		List<TreeTableViewNode> list = new List<TreeTableViewNode>();
		List<int> list2 = new List<int>();
		foreach (TreeTableViewNode node in nodes)
		{
			list.Add(node);
			list2.Add(nIndex);
			_list.Insert(nIndex++, node);
		}
		OnInserted(new TreeTableViewNodeCollectionEventArgs(list2.ToArray(), list.ToArray()));
	}

	private void OnCleared(TreeTableViewNodeCollectionEventArgs e)
	{
		if (_ehCleared != null)
		{
			object[] args = new object[2] { this, e };
			_ehCleared.Invoke(args);
		}
	}

	protected virtual void OnInserted(TreeTableViewNodeCollectionEventArgs e)
	{
		if (_ehInserted != null)
		{
			object[] args = new object[2] { this, e };
			_ehInserted.Invoke(args);
		}
	}

	protected virtual void OnRemoved(TreeTableViewNodeCollectionEventArgs e)
	{
		if (_ehRemoved != null)
		{
			object[] args = new object[2] { this, e };
			_ehRemoved.Invoke(args);
		}
	}

	protected virtual void OnReplaced(TreeTableViewNodeCollectionEventArgs e)
	{
		if (_ehReplaced != null)
		{
			object[] args = new object[2] { this, e };
			_ehReplaced.Invoke(args);
		}
	}

	public virtual void Remove(TreeTableViewNode node)
	{
		if (IsReadOnly)
		{
			throw new NotSupportedException("The collection is read-only.");
		}
		Remove(IndexOf(node), node);
	}

	private void Remove(int nIndex, TreeTableViewNode node)
	{
		if (nIndex >= 0)
		{
			_list.RemoveAt(nIndex);
			OnRemoved(new TreeTableViewNodeCollectionEventArgs(nIndex, node));
		}
	}

	public virtual void RemoveAt(int nIndex)
	{
		if (IsReadOnly)
		{
			throw new NotSupportedException("The collection is read-only.");
		}
		Remove(nIndex, this[nIndex]);
	}

	IEnumerator<TreeTableViewNode> IEnumerable<TreeTableViewNode>.GetEnumerator()
	{
		foreach (TreeTableViewNode item in _list)
		{
			yield return item;
		}
	}

	int IList.Add(object obj)
	{
		return Add((TreeTableViewNode)obj);
	}

	bool IList.Contains(object obj)
	{
		return Contains((TreeTableViewNode)obj);
	}

	int IList.IndexOf(object obj)
	{
		return IndexOf((TreeTableViewNode)obj);
	}

	void IList.Insert(int nIndex, object obj)
	{
		Insert(nIndex, (TreeTableViewNode)obj);
	}

	void IList.Remove(object obj)
	{
		Remove((TreeTableViewNode)obj);
	}
}
