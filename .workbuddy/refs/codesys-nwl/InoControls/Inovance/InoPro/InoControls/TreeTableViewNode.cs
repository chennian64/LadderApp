using System;
using System.Collections;
using System.Drawing;
using System.Windows.Forms;
using Inovance.InoPro.InoControls.Collections;
using _3S.CoDeSys.PInvoke;

namespace Inovance.InoPro.InoControls;

public class TreeTableViewNode
{
	private bool _bExpanded;

	private TreeTableViewCellValueCollection _cellValues = new TreeTableViewCellValueCollection();

	private ListViewItem _item;

	private TreeTableViewNodeCollection _nodes;

	private TreeTableViewNodeCollection _owner;

	private object _tag;

	public Rectangle Bounds
	{
		get
		{
			if (View != null)
			{
				return GetBounds(View.GetModelColumnIndex(0), CellBoundsPortion.Node);
			}
			return Rectangle.Empty;
		}
	}

	public TreeTableViewCellValueCollection CellValues => _cellValues;

	public bool Displayed
	{
		get
		{
			if (View != null)
			{
				return new Rectangle(0, 0, View.Width, View.Height).IntersectsWith(Bounds);
			}
			return false;
		}
	}

	public bool Expanded => _bExpanded;

	public TreeTableViewNode FirstNode
	{
		get
		{
			if (Nodes.Count <= 0)
			{
				return null;
			}
			return Nodes[0];
		}
	}

	public bool Focused
	{
		get
		{
			if (View == null)
			{
				return false;
			}
			return View.FocusedNode == this;
		}
	}

	public int Index
	{
		get
		{
			if (_owner == null)
			{
				return -1;
			}
			return _owner.IndexOf(this);
		}
	}

	internal ListViewItem Item
	{
		get
		{
			return _item;
		}
		set
		{
			if (value == null && _item == null)
			{
				throw new InvalidOperationException("This node has not been associated with an item yet.");
			}
			if (value != null && _item != null)
			{
				throw new InvalidOperationException("This node is already associated with an item.");
			}
			_item = value;
		}
	}

	public TreeTableViewNode LastNode
	{
		get
		{
			if (Nodes.Count <= 0)
			{
				return null;
			}
			return Nodes[Nodes.Count - 1];
		}
	}

	internal int Level
	{
		get
		{
			if (Parent == null)
			{
				return 0;
			}
			return Parent.Level + 1;
		}
	}

	public TreeTableViewNode NextNode
	{
		get
		{
			if (_owner != null)
			{
				int index = Index;
				if (index + 1 < _owner.Count)
				{
					return _owner[index + 1];
				}
			}
			return null;
		}
	}

	public TreeTableViewNode NextVisibleNode
	{
		get
		{
			if (View == null)
			{
				return null;
			}
			return View.GetNextVisibleNode(this);
		}
	}

	public TreeTableViewNodeCollection Nodes => _nodes;

	internal TreeTableViewNodeCollection Owner
	{
		get
		{
			return _owner;
		}
		set
		{
			_owner = value;
		}
	}

	public TreeTableViewNode Parent
	{
		get
		{
			if (_owner == null)
			{
				return null;
			}
			return _owner.OwningNode;
		}
	}

	public TreeTableViewNode PrevNode
	{
		get
		{
			if (_owner != null)
			{
				int index = Index;
				if (index - 1 >= 0)
				{
					return _owner[index - 1];
				}
			}
			return null;
		}
	}

	public TreeTableViewNode PrevVisibleNode
	{
		get
		{
			if (View == null)
			{
				return null;
			}
			return View.GetPrevVisibleNode(this);
		}
	}

	public bool Selected
	{
		get
		{
			if (View == null)
			{
				return false;
			}
			return View.IsSelected(this);
		}
		set
		{
			if (View != null)
			{
				View.SetSelected(this, value);
			}
		}
	}

	private object Tag
	{
		get
		{
			return _tag;
		}
		set
		{
			_tag = value;
		}
	}

	public TreeTableView View
	{
		get
		{
			if (_owner == null)
			{
				return null;
			}
			return _owner.OwningView;
		}
	}

	public bool Visible
	{
		get
		{
			if (Parent == null)
			{
				return View != null;
			}
			if (Parent.Visible)
			{
				return Parent.Expanded;
			}
			return false;
		}
	}

	public TreeTableViewNode()
	{
		_nodes = new TreeTableViewNodeCollection(this);
		_nodes.Inserted += OnNodesInserted;
		_nodes.Removed += OnNodesRemoved;
		_nodes.Replaced += OnNodesReplaced;
		_nodes.Cleared += OnCleared;
		_cellValues.Changed += OnCellValuesChanged;
	}

	public bool BeginEdit(int nModelColumnIndex)
	{
		if (View == null)
		{
			return false;
		}
		return View.BeginEdit(this, nModelColumnIndex);
	}

	public bool BeginEdit(int nModelColumnIndex, char cImmediate)
	{
		if (View == null)
		{
			return false;
		}
		return View.BeginEdit(this, nModelColumnIndex, cImmediate, 0L);
	}

	public void Collapse()
	{
		if (!_bExpanded)
		{
			return;
		}
		if (View != null)
		{
			if (View.BeginCollapse(this))
			{
				_bExpanded = false;
				View.EndCollapse(this);
			}
		}
		else
		{
			_bExpanded = false;
		}
	}

	public void CollapseAll()
	{
		Collapse();
		if (!Expanded)
		{
			IEnumerator enumerator = Nodes.GetEnumerator();
			while (enumerator.MoveNext())
			{
				((TreeTableViewNode)enumerator.Current).CollapseAll();
			}
		}
	}

	public void EndEdit(int nModelColumnIndex, bool bCancel)
	{
		if (View != null && View.IsEditing(this, nModelColumnIndex))
		{
			View.EndEdit(bCancel);
		}
	}

	public void EnsureVisible(int nModelColumnIndex)
	{
		ExpandParents();
		if (View != null)
		{
			View.ScrollIntoView(this, nModelColumnIndex);
		}
	}

	public void Expand()
	{
		if (_bExpanded)
		{
			return;
		}
		if (View != null)
		{
			if (View.BeginExpand(this, bTriggerEvent: true))
			{
				_bExpanded = true;
				View.EndExpand(this);
			}
		}
		else
		{
			_bExpanded = true;
		}
	}

	public void ExpandAll()
	{
		Expand();
		if (Expanded)
		{
			IEnumerator enumerator = Nodes.GetEnumerator();
			while (enumerator.MoveNext())
			{
				((TreeTableViewNode)enumerator.Current).ExpandAll();
			}
		}
	}

	public void ExpandAll(DateTime stopAfter)
	{
		Expand();
		if (!Expanded)
		{
			return;
		}
		foreach (TreeTableViewNode node in Nodes)
		{
			if (DateTime.Now > stopAfter)
			{
				break;
			}
			node.ExpandAll(stopAfter);
		}
	}

	private void ExpandParents()
	{
		if (Parent != null)
		{
			Parent.ExpandParents();
			Parent.Expand();
		}
	}

	public void Focus(int nModelColumnIndex)
	{
		if (View != null)
		{
			View.Focus(this, nModelColumnIndex);
		}
	}

	public void Focus(int nModelColumnIndex, bool bScroll)
	{
		if (View != null)
		{
			View.Focus(this, nModelColumnIndex, bScroll);
		}
	}

	public Rectangle GetBounds(int nModelColumnIndex, CellBoundsPortion portion)
	{
		if (View != null)
		{
			return View.GetBounds(this, nModelColumnIndex, portion);
		}
		return Rectangle.Empty;
	}

	public int GetNodeCount(bool bIncludeSubtrees)
	{
		int num = Nodes.Count;
		if (bIncludeSubtrees)
		{
			foreach (TreeTableViewNode node in Nodes)
			{
				num += node.GetNodeCount(bIncludeSubtrees: true);
			}
		}
		return num;
	}

	public bool IsEditing(int nModelColumnIndex)
	{
		if (View == null)
		{
			return false;
		}
		return View.IsEditing(this, nModelColumnIndex);
	}

	public bool IsFocused(out int nModelColumnIndex)
	{
		nModelColumnIndex = -1;
		if (View != null)
		{
			return this == View.GetFocusedNode(out nModelColumnIndex);
		}
		return false;
	}

	private void OnCellValuesChanged(object sender, EventArgs e)
	{
		if (View != null)
		{
			View.CellValuesChanged(this);
		}
	}

	private void OnCleared(object sender, TreeTableViewNodeCollectionEventArgs e)
	{
		OnNodesRemoved(sender, e);
	}

	private void OnNodesInserted(object sender, TreeTableViewNodeCollectionEventArgs e)
	{
		for (int i = 0; i < e.Nodes.Length; i++)
		{
			TreeTableViewNode treeTableViewNode = e.Nodes[i];
			int nIndex = e.Indices[i];
			if (treeTableViewNode.Owner != null)
			{
				throw new InvalidOperationException("The node is already associated with another collection.");
			}
			treeTableViewNode.Owner = Nodes;
			if (View != null)
			{
				View.NodeInserted(nIndex, treeTableViewNode);
			}
		}
	}

	private void OnNodesRemoved(object sender, TreeTableViewNodeCollectionEventArgs e)
	{
		for (int i = 0; i < e.Nodes.Length; i++)
		{
			TreeTableViewNode treeTableViewNode = e.Nodes[i];
			if (View != null)
			{
				View.NodeRemoved(treeTableViewNode);
			}
			treeTableViewNode.Owner = null;
		}
	}

	private void OnNodesReplaced(object sender, TreeTableViewNodeCollectionEventArgs e)
	{
		for (int i = 0; i < e.Nodes.Length; i++)
		{
			TreeTableViewNode treeTableViewNode = e.Nodes[i];
			TreeTableViewNode treeTableViewNode2 = e.OldNodes[i];
			int nIndex = e.Indices[i];
			if (treeTableViewNode.Owner != null)
			{
				throw new InvalidOperationException("The node is already associated with another collection.");
			}
			treeTableViewNode.Owner = Nodes;
			if (View != null)
			{
				View.NodeReplaced(nIndex, treeTableViewNode2, treeTableViewNode);
			}
			treeTableViewNode2.Owner = null;
		}
	}

	public void Remove()
	{
		if (_owner != null)
		{
			_owner.Remove(this);
		}
	}

	public void Toggle()
	{
		try
		{
			if (View != null)
			{
				View.BeginUpdate();
			}
			if ((User32.GetKeyState(17) & 0x8000) == 0)
			{
				if (Expanded)
				{
					Collapse();
				}
				else
				{
					Expand();
				}
			}
			else if (Expanded)
			{
				CollapseAll();
			}
			else
			{
				ExpandAll();
			}
		}
		finally
		{
			if (View != null)
			{
				View.EndUpdate();
			}
		}
	}
}
