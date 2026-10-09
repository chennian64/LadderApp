using System;
using System.Collections;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using Inovance.InoPro.InoControls.Collections;
using TD.SandBar;
using _3S.CoDeSys.PInvoke;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class PropertyControl : UserControl
{
	private class SelectedNode
	{
		private int _iCountChilds;

		private string _stUniqueId;

		internal int CountChilds => _iCountChilds;

		internal string UniqueId => _stUniqueId;

		internal SelectedNode(string stUniqueId, int iCountChilds)
		{
			_stUniqueId = stUniqueId;
			_iCountChilds = iCountChilds;
		}
	}

	private delegate void TwoIntDelegate(int i1, int i2);

	private bool _bChangeOfColumnWidthByHeaderDoubleClick;

	private bool _bColumnWidthLimited;

	private bool _bInEnablePropertyNodes;

	private bool _bInLoadSaveProperties;

	private bool _bInRestoreExpandedNodes;

	private bool _bInRestoreSelectedNodes;

	private bool _bShowExpert;

	private WeakMulticastDelegate _ehColumnWidthsChanged;

	private int _iAvailableHorizontalSpace;

	private int _iLimitedColumnWidth;

	private int[] _lastValidColumnsWidths;

	private PropertyModel _model;

	private IPropertyModelProvider _modelProvider;

	private int[] _nColumnWidths;

	private bool _oldVerticalScrollbarVisible;

	private string _stPrevCategory = string.Empty;

	private string[] _tempExpandedNodes;

	private SelectedNode[] _tempSelectedNodes;

	private TD.SandBar.ToolBar _toolBar;

	private const int MIN_COLUMN_WIDTH = 15;

	private IContainer components;

	private ButtonItem _expertButtonItem;

	private DropDownMenuItem _filterMenuItem;

	private GroupBox _groupBoxDesciption;

	private Label _labelDescription;

	private Panel _panelDescription;

	private MenuButtonItem _sortAscendingMenuItem;

	private DropDownMenuItem _sortByMenuItem;

	private MenuButtonItem _sortByNameMenuItem;

	private MenuButtonItem _sortByTypeMenuItem;

	private MenuButtonItem _sortDescendingMenuItem;

	private DropDownMenuItem _sortOrderMenuItem;

	private TreeTableView _treeTableView;

	private MenuButtonItem[] AllCategoryItems
	{
		get
		{
			MenuButtonItem[] array = new MenuButtonItem[_filterMenuItem.Items.Count];
			MenuItemBase.MenuItemCollection items = _filterMenuItem.Items;
			ToolbarItemBase[] array2 = array;
			items.CopyTo(array2, 0);
			return array;
		}
	}

	public int[] ColumnWidths
	{
		get
		{
			return _nColumnWidths;
		}
		set
		{
			_nColumnWidths = value;
		}
	}

	public IPropertyModelProvider PropertyModelProvider
	{
		get
		{
			return _modelProvider;
		}
		set
		{
			_modelProvider = value;
			if (_modelProvider != null && _modelProvider.PropertyModel != null)
			{
				_model = (PropertyModel)_modelProvider.PropertyModel;
				if (_model.PropertyModelProvider == null)
				{
					_model.PropertyModelProvider = _modelProvider;
				}
				_model.Reload();
			}
			else
			{
				_model = new PropertyModel();
			}
			try
			{
				_treeTableView.BeginUpdate();
				_treeTableView.Model = _model;
				LoadProperties(bCancelEdit: false);
				UpdateColumnWidths();
				ReloadCommandBar();
			}
			finally
			{
				_treeTableView.EndUpdate();
			}
		}
	}

	public bool ShowExpert
	{
		get
		{
			return _bShowExpert;
		}
		set
		{
			_bShowExpert = value;
			_expertButtonItem.Visible = _bShowExpert;
		}
	}

	public bool SortAscending
	{
		get
		{
			return _model.SortAscending;
		}
		set
		{
			_model.SortAscending = value;
		}
	}

	public string SortByCategory
	{
		get
		{
			return _model.SortByCategory;
		}
		set
		{
			_model.SortByCategory = value;
			SetCategoryCheckBox(value);
			ComponentResourceManager componentResourceManager = new ComponentResourceManager(typeof(PropertyControl));
			if (string.IsNullOrEmpty(value))
			{
				_expertButtonItem.Icon = (Icon)componentResourceManager.GetObject("_expertButtonItem.Icon");
			}
			else
			{
				_expertButtonItem.Icon = (Icon)componentResourceManager.GetObject("_expertButtonItemUnchecked.Icon");
			}
		}
	}

	public bool SortByType
	{
		get
		{
			return _model.SortByType;
		}
		set
		{
			_model.SortByType = value;
		}
	}

	public event EventHandler ColumnWidthsChanged
	{
		add
		{
			_ehColumnWidthsChanged = WeakMulticastDelegate.CombineUnique(_ehColumnWidthsChanged, value);
		}
		remove
		{
			_ehColumnWidthsChanged = WeakMulticastDelegate.Remove(_ehColumnWidthsChanged, value);
		}
	}

	public PropertyControl()
	{
		InitializeComponent();
		_expertButtonItem.Visible = _bShowExpert;
		_treeTableView.ColumnWidthChanged += OnColumnWidthChanged;
		_treeTableView.ColumnWidthChanging += OnColumnWidthChanging;
		_treeTableView.LastColumnResizable = false;
		_treeTableView.OnlyWhenFocused = true;
		_treeTableView.ColumnDblClick += OnColumnHeaderDblClick;
	}

	private void _expertButtonItem_Activate(object sender, EventArgs e)
	{
		if (string.IsNullOrEmpty(SortByCategory))
		{
			ShowPrevCategory();
			return;
		}
		_stPrevCategory = SortByCategory;
		ShowAllCategories();
	}

	private void AdaptColumnWidths()
	{
		AssignColumnWidths(_treeTableView.Columns[0].Width);
	}

	private string AddUniqueNodeIdToList(TreeTableViewNode node, List<string> listToFill)
	{
		PropertyNode propertyNode = _treeTableView.GetModelNode(node) as PropertyNode;
		string text = null;
		if (propertyNode != null)
		{
			IPropertyNode2 propertyNode2 = propertyNode;
			IPropertyNode6 propertyNode3 = propertyNode;
			if (propertyNode3 != null)
			{
				text = (propertyNode3.UniqueId = GetQualifiedNodeName(propertyNode));
			}
			else if (propertyNode2 != null)
			{
				text = propertyNode2.Id;
			}
		}
		if (text != null)
		{
			listToFill?.Add(text);
		}
		return text;
	}

	private void AssignColumnWidths(int wishedFirstColumnWidth)
	{
		int num = _treeTableView.ClientSize.Width;
		if (IsVerticalScrollbarVisible())
		{
			num -= SystemInformation.VerticalScrollBarWidth;
		}
		int num2 = Math.Max(15, Math.Min(num - 15, wishedFirstColumnWidth));
		int num3 = Math.Max(15, num - num2);
		if (num2 > _treeTableView.Columns[0].Width)
		{
			_treeTableView.Columns[1].Width = num3;
			_treeTableView.Columns[0].Width = num2;
		}
		else
		{
			_treeTableView.Columns[0].Width = num2;
			_treeTableView.Columns[1].Width = num3;
		}
	}

	private void AssignSecondColumnWidth(int availableSpace, int firstColWidth)
	{
		int num = Math.Max(15, availableSpace - firstColWidth);
		_treeTableView.Columns[1].Width = num;
	}

	public void ChangeSelection(IPropertyNode[] nodes)
	{
		TreeTableViewNode[] array = new TreeTableViewNode[_treeTableView.SelectedNodes.Count];
		_treeTableView.SelectedNodes.CopyTo(array, 0);
		TreeTableViewNode[] array2 = array;
		for (int i = 0; i < array2.Length; i++)
		{
			array2[i].Selected = false;
		}
		bool flag = true;
		foreach (IPropertyNode node in nodes)
		{
			ITreeTableNode modelNode = _model.GetModelNode(node) as ITreeTableNode;
			TreeTableViewNode viewNode = _treeTableView.GetViewNode(modelNode);
			if (viewNode != null)
			{
				viewNode.Selected = true;
				if (flag)
				{
					viewNode.Focus(1);
					viewNode.EnsureVisible(1);
					flag = false;
				}
			}
		}
	}

	public void CollapseAll()
	{
		_treeTableView.CollapseAll();
	}

	private void CollectExpandedNodes(TreeTableViewNodeCollection nodes, List<string> listToFill)
	{
		foreach (TreeTableViewNode node in nodes)
		{
			if (node.Expanded && 0 < node.GetNodeCount(bIncludeSubtrees: true))
			{
				AddUniqueNodeIdToList(node, listToFill);
			}
			CollectExpandedNodes(node.Nodes, listToFill);
		}
	}

	private void DetermineAvailableHorizontalSpace()
	{
		int num = _treeTableView.ClientSize.Width;
		if (IsVerticalScrollbarVisible())
		{
			num -= SystemInformation.VerticalScrollBarWidth;
		}
		_iAvailableHorizontalSpace = num;
	}

	private void EnablePropertyNodes()
	{
		if (_bInEnablePropertyNodes)
		{
			return;
		}
		try
		{
			_bInEnablePropertyNodes = true;
			TreeTableViewNode treeTableViewNode = _treeTableView.TopNode;
			ArrayList arrayList = new ArrayList();
			while (treeTableViewNode != null && treeTableViewNode.Displayed)
			{
				if (_treeTableView.GetModelNode(treeTableViewNode) is PropertyNode value)
				{
					arrayList.Add(value);
				}
				treeTableViewNode = treeTableViewNode.NextVisibleNode;
			}
			PropertyNode[] array = new PropertyNode[arrayList.Count];
			arrayList.CopyTo(array);
		}
		finally
		{
			_bInEnablePropertyNodes = false;
		}
	}

	public void EndEdit(bool bCancelEdit)
	{
		_treeTableView.EndEdit(bCancelEdit);
	}

	public void ExpandAll()
	{
		_treeTableView.ExpandAll();
	}

	private void ExpandNodesByIds(IEnumerable<string> nodeIdsToExpand)
	{
		foreach (string item in nodeIdsToExpand)
		{
			ITreeTableNode treeTableNode = (ITreeTableNode)_model.GetNodeFromStringId(item);
			if (treeTableNode == null)
			{
				continue;
			}
			TreeTableViewNode viewNode = _treeTableView.GetViewNode(treeTableNode);
			if (viewNode != null)
			{
				viewNode.ExpandAll();
				while (viewNode != null)
				{
					viewNode.Expand();
					viewNode = viewNode.Parent;
				}
			}
		}
	}

	public long GetEditPositionOffset(IPropertyNode node, int nIndex)
	{
		IPropertyNode modelNode = _model.GetModelNode(node);
		if (modelNode != null)
		{
			TreeTableViewNode viewNode = _treeTableView.GetViewNode((ITreeTableNode)modelNode);
			return _treeTableView.GetEditPositionOffset(viewNode, nIndex);
		}
		return 0L;
	}

	public int GetNodeCount()
	{
		return _treeTableView.Nodes.Count;
	}

	private string GetQualifiedNodeName(PropertyNode propertyNode)
	{
		if (propertyNode == null)
		{
			return string.Empty;
		}
		string text = propertyNode.Id;
		IPropertyItem propertyItem = propertyNode.PropertyItem;
		if (propertyItem != null)
		{
			text = propertyItem.Name;
		}
		if (propertyNode.Parent == null)
		{
			return text;
		}
		TreeTableViewNode viewNode = _treeTableView.GetViewNode(propertyNode.Parent);
		PropertyNode propertyNode2 = _treeTableView.GetModelNode(viewNode) as PropertyNode;
		return GetQualifiedNodeName(propertyNode2) + "." + text;
	}

	private string GetQualifiedNodeName(TreeTableViewNode viewNode)
	{
		if (viewNode == null)
		{
			return string.Empty;
		}
		if (!(_treeTableView.GetModelNode(viewNode) is PropertyNode { UniqueId: var text } propertyNode))
		{
			return string.Empty;
		}
		if (string.IsNullOrEmpty(text))
		{
			text = GetQualifiedNodeName(propertyNode);
			propertyNode.UniqueId = text;
		}
		return text;
	}

	public IPropertyNode[] GetSelectedNodes()
	{
		IPropertyNode[] array = new IPropertyNode[_treeTableView.SelectedNodes.Count];
		for (int i = 0; i < _treeTableView.SelectedNodes.Count; i++)
		{
			TreeTableViewNode viewNode = _treeTableView.SelectedNodes[i];
			IPropertyNode node = _treeTableView.GetModelNode(viewNode) as IPropertyNode;
			array[i] = _model.GetProviderNode(node);
		}
		return array;
	}

	public int GetSelectionCount()
	{
		return _treeTableView.SelectedNodes.Count;
	}

	public TreeTableViewNode GetViewNode(IPropertyNode modelNode)
	{
		TreeTableViewNode treeTableViewNode = ((modelNode != null) ? _treeTableView.GetViewNode((ITreeTableNode)modelNode) : null);
		if (treeTableViewNode != null || modelNode == null || modelNode.ParentNode == null)
		{
			return treeTableViewNode;
		}
		TreeTableViewNode viewNode = _treeTableView.GetViewNode((ITreeTableNode)modelNode.ParentNode);
		if (viewNode != null)
		{
			_treeTableView.BeginExpand(viewNode, bTriggerEvent: false);
		}
		if (modelNode == null)
		{
			return null;
		}
		return _treeTableView.GetViewNode((ITreeTableNode)modelNode);
	}

	private bool IsVerticalScrollbarVisible()
	{
		Point p = new Point(_treeTableView.Width - 3, 3);
		p = _treeTableView.PointToScreen(p);
		return User32.SendMessage(_treeTableView.Controls[0].Handle, 132, 0u, (uint)(p.X | (p.Y << 16))) == 7;
	}

	private void LoadProperties(bool bCancelEdit)
	{
		if (_bInLoadSaveProperties)
		{
			return;
		}
		_treeTableView.GetNodeCount(bIncludeSubTrees: false);
		_treeTableView.EndEdit(bCancelEdit);
		try
		{
			_treeTableView.BeginUpdate();
			_bInLoadSaveProperties = true;
			StoreSelectedNodes();
			StoreExpandedNodes();
			IEnumerable<string> enumerable = _model.Load();
			if (_treeTableView.GetNodeCount(bIncludeSubTrees: false) <= 0 && _model.NodeCount > 0)
			{
				if (_model.PropertyModelProvider is IPropertyModelProvider3 propertyModelProvider)
				{
					SortByCategory = propertyModelProvider.DefaultCategory;
				}
				else
				{
					SortByCategory = "";
				}
				enumerable = _model.Load();
			}
			Size size = _treeTableView.Size;
			if (_treeTableView.GetNodeCount(bIncludeSubTrees: true) * 20 < size.Height)
			{
				_treeTableView.ExpandAll();
			}
			else
			{
				RestoreExpandedNodes();
			}
			if (enumerable != null)
			{
				ExpandNodesByIds(enumerable);
			}
			RestoreSelectedNodes();
			RestoreTopmostNode();
		}
		finally
		{
			_treeTableView.EndUpdate();
			_bInLoadSaveProperties = false;
		}
	}

	private void OnBtnShowAllCategoriesClick(object sender, EventArgs e)
	{
		ShowAllCategories();
		(sender as MenuButtonItem).Checked = true;
	}

	private void OnColumnHeaderDblClick(object sender, ColumnClickEventArgs e)
	{
		_bChangeOfColumnWidthByHeaderDoubleClick = true;
	}

	private void OnColumnWidthChanged(object sender, EventArgs e)
	{
		if (_bColumnWidthLimited)
		{
			_bColumnWidthLimited = false;
			if (sender is TreeTableView treeTableView && treeTableView.Columns[0].Width > _iLimitedColumnWidth)
			{
				treeTableView.Columns[0].Width = _iLimitedColumnWidth;
			}
		}
		else if (sender is TreeTableView treeTableView2)
		{
			int num = 0;
			ListView.ColumnHeaderCollection columns = treeTableView2.Columns;
			int[] array = new int[_nColumnWidths.Length];
			for (int i = 0; i < _nColumnWidths.Length; i++)
			{
				num += columns[i].Width;
				array[i] = columns[i].Width;
			}
			if (_bChangeOfColumnWidthByHeaderDoubleClick)
			{
				_lastValidColumnsWidths = new int[_nColumnWidths.Length];
				_lastValidColumnsWidths[0] = columns[0].Width;
				_lastValidColumnsWidths[1] = _iAvailableHorizontalSpace - columns[0].Width;
				columns[1].Width = _lastValidColumnsWidths[1];
			}
			else if (num <= _iAvailableHorizontalSpace)
			{
				_lastValidColumnsWidths = array;
			}
			else if (_lastValidColumnsWidths != null)
			{
				for (int j = 0; j < _nColumnWidths.Length; j++)
				{
					columns[j].Width = _lastValidColumnsWidths[j];
				}
			}
		}
		SetColumnWidths();
		RaiseColumnWidthsChanged(EventArgs.Empty);
		_bChangeOfColumnWidthByHeaderDoubleClick = false;
	}

	private void OnColumnWidthChanging(object sender, ColumnWidthChangingEventArgs e)
	{
		DetermineAvailableHorizontalSpace();
		if (e.ColumnIndex == 0)
		{
			int num = Math.Max(15, Math.Min(_iAvailableHorizontalSpace - 15, e.NewWidth));
			if (e.NewWidth > num)
			{
				e.NewWidth = num;
				e.Cancel = true;
				_bColumnWidthLimited = true;
				_iLimitedColumnWidth = num;
			}
			if (e.NewWidth < _treeTableView.Columns[0].Width)
			{
				object[] args = new object[2] { _iAvailableHorizontalSpace, e.NewWidth };
				BeginInvoke(new TwoIntDelegate(AssignSecondColumnWidth), args);
			}
			else
			{
				AssignSecondColumnWidth(_iAvailableHorizontalSpace, e.NewWidth);
			}
		}
	}

	private void OnFilterByCategory(object sender, EventArgs e)
	{
		MenuButtonItem menuButtonItem = sender as MenuButtonItem;
		ResetCheckboxes();
		menuButtonItem.Checked = true;
		SortByCategory = menuButtonItem.Text;
		LoadProperties(bCancelEdit: false);
		UpdateColumnWidths();
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
		if (_modelProvider != null && _modelProvider.PropertyModel != null)
		{
			_model = (PropertyModel)_modelProvider.PropertyModel;
			_model.PropertyModelProvider = _modelProvider;
			_model.Reload();
		}
		else
		{
			_model = new PropertyModel();
		}
		try
		{
			_treeTableView.BeginUpdate();
			_treeTableView.Model = _model;
			LoadProperties(bCancelEdit: false);
			UpdateColumnWidths();
			ReloadCommandBar();
		}
		finally
		{
			_treeTableView.EndUpdate();
		}
	}

	private void OnSortAscending(object sender, EventArgs e)
	{
		SortAscending = true;
		LoadProperties(bCancelEdit: false);
		UpdateColumnWidths();
	}

	private void OnSortByMenuItemBeforePopup(object sender, MenuPopupEventArgs e)
	{
		_sortByTypeMenuItem.Checked = SortByType;
		_sortByNameMenuItem.Checked = !SortByType;
	}

	private void OnSortByName(object sender, EventArgs e)
	{
		SortByCategory = "";
		SortByType = false;
		LoadProperties(bCancelEdit: false);
		UpdateColumnWidths();
	}

	private void OnSortByType(object sender, EventArgs e)
	{
		SortByCategory = "";
		SortByType = true;
		LoadProperties(bCancelEdit: false);
		UpdateColumnWidths();
	}

	private void OnSortDescending(object sender, EventArgs e)
	{
		SortAscending = false;
		LoadProperties(bCancelEdit: false);
		UpdateColumnWidths();
	}

	private void OnSortOrderMenuItemBeforePopup(object sender, MenuPopupEventArgs e)
	{
		_sortAscendingMenuItem.Checked = SortAscending;
		_sortDescendingMenuItem.Checked = !SortAscending;
	}

	private void OnTreeTableViewAfterCollapse(object sender, TreeTableViewEventArgs e)
	{
		EnablePropertyNodes();
		AdaptColumnWidths();
	}

	private void OnTreeTableViewAfterExpand(object sender, TreeTableViewEventArgs e)
	{
		EnablePropertyNodes();
		AdaptColumnWidths();
	}

	private void OnTreeTableViewPaint(object sender, PaintEventArgs e)
	{
		if (IsVerticalScrollbarVisible() != _oldVerticalScrollbarVisible)
		{
			_oldVerticalScrollbarVisible = IsVerticalScrollbarVisible();
			AdaptColumnWidths();
		}
	}

	private void OnTreeTableViewScroll(object sender, EventArgs e)
	{
		EnablePropertyNodes();
	}

	private void OnTreeTableViewSelectionChanged(object sender, EventArgs e)
	{
		IPropertyNode[] selectedNodes = GetSelectedNodes();
		_labelDescription.Text = string.Empty;
		if (selectedNodes != null && selectedNodes.Length != 0)
		{
			IPropertyItem propertyItem = selectedNodes[0].PropertyItem;
			if (propertyItem.Description != null && propertyItem.Description.Length > 0)
			{
				_labelDescription.Text = propertyItem.Description;
			}
		}
	}

	private void OnTreeTableViewSizeChanged(object sender, EventArgs e)
	{
		DetermineAvailableHorizontalSpace();
		EnablePropertyNodes();
		UpdateColumnWidths();
	}

	protected void RaiseColumnWidthsChanged(EventArgs e)
	{
		if (_ehColumnWidthsChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehColumnWidthsChanged.Invoke(args);
		}
	}

	private void ReloadCommandBar()
	{
		_filterMenuItem.Items.Clear();
		_filterMenuItem.Items.Add(Strings.PropertyControl_Show_AllCategories, OnBtnShowAllCategoriesClick);
		string[] categories = _model.GetCategories();
		bool beginGroup = true;
		if (categories != null)
		{
			string[] array = categories;
			for (int i = 0; i < array.Length; i++)
			{
				MenuButtonItem item = new MenuButtonItem(array[i], OnFilterByCategory)
				{
					BeginGroup = beginGroup
				};
				beginGroup = false;
				_filterMenuItem.Items.Add(item);
			}
		}
		SetCategoryCheckBox(SortByCategory);
	}

	private void ResetCheckboxes()
	{
		MenuButtonItem[] allCategoryItems = AllCategoryItems;
		for (int i = 0; i < allCategoryItems.Length; i++)
		{
			allCategoryItems[i].Checked = false;
		}
	}

	private void RestoreExpandedNodes()
	{
		try
		{
			if (!(_modelProvider is IPropertyModelProvider2))
			{
				_treeTableView.ExpandAll();
				return;
			}
			_bInRestoreExpandedNodes = true;
			string[] array = null;
			IPropertyModelProvider2 propertyModelProvider = _modelProvider as IPropertyModelProvider2;
			if (propertyModelProvider.ExpansionType == PropertyNodeExpansionType.EXPAND_ALL)
			{
				_treeTableView.ExpandAll();
			}
			else if (propertyModelProvider.ExpansionType == PropertyNodeExpansionType.COLLAPSE_ALL)
			{
				_treeTableView.CollapseAll();
			}
			else
			{
				if (propertyModelProvider.ExpansionType != PropertyNodeExpansionType.EXPAND_AS_BEFORE)
				{
					return;
				}
				array = ((!(propertyModelProvider.PersistenceGuid != Guid.Empty)) ? _tempExpandedNodes : propertyModelProvider.GetExpandedNodes(propertyModelProvider.PersistenceGuid));
				if (array != null)
				{
					string[] array2 = array;
					foreach (string stId in array2)
					{
						ITreeTableNode modelNode = (PropertyNode)_model.GetNodeFromStringId(stId);
						_treeTableView.GetViewNode(modelNode)?.Expand();
					}
				}
			}
		}
		finally
		{
			_bInRestoreExpandedNodes = false;
		}
	}

	private void RestoreSelectedNodes()
	{
		try
		{
			_bInRestoreSelectedNodes = true;
			bool flag = false;
			if (_tempSelectedNodes != null)
			{
				IEnumerator enumerator = _treeTableView.SelectedNodes.GetEnumerator();
				while (enumerator.MoveNext())
				{
					((TreeTableViewNode)enumerator.Current).Selected = false;
				}
				SelectedNode[] tempSelectedNodes = _tempSelectedNodes;
				foreach (SelectedNode selectedNode in tempSelectedNodes)
				{
					string uniqueId = selectedNode.UniqueId;
					ITreeTableNode treeTableNode = _model.GetNodeFromStringId(uniqueId) as ITreeTableNode;
					TreeTableViewNode viewNode = _treeTableView.GetViewNode(treeTableNode);
					if (viewNode != null)
					{
						viewNode.EnsureVisible(1);
						viewNode.Selected = true;
						viewNode.Focus(1);
						flag = true;
						if (selectedNode.CountChilds != treeTableNode.ChildCount)
						{
							viewNode.Expand();
						}
					}
				}
			}
			if (!flag)
			{
				TreeTableViewNodeCollection nodes = _treeTableView.Nodes;
				if (nodes.Count > 0)
				{
					nodes[0].EnsureVisible(1);
					nodes[0].Selected = true;
					nodes[0].Focus(1);
				}
			}
		}
		finally
		{
			_bInRestoreSelectedNodes = false;
		}
	}

	private void RestoreTopmostNode()
	{
		if (!(_modelProvider is IPropertyModelProvider4 propertyModelProvider))
		{
			return;
		}
		string topmostNode = propertyModelProvider.GetTopmostNode(propertyModelProvider.PersistenceGuid);
		if (string.IsNullOrEmpty(topmostNode))
		{
			return;
		}
		bool flag = false;
		int visibleRowCount = _treeTableView.VisibleRowCount;
		int num = 0;
		while (!flag && num < visibleRowCount)
		{
			string value = string.Empty;
			TreeTableViewNode nodeAtRow = _treeTableView.GetNodeAtRow(num);
			if (nodeAtRow != null)
			{
				PropertyNode propertyNode = _treeTableView.GetModelNode(nodeAtRow) as PropertyNode;
				value = GetQualifiedNodeName(propertyNode);
			}
			if (topmostNode.Equals(value))
			{
				_treeTableView.TopNode = nodeAtRow;
			}
			else
			{
				num++;
			}
		}
	}

	public void SelectAll()
	{
		try
		{
			_treeTableView.BeginUpdate();
			for (TreeTableViewNode treeTableViewNode = ((_treeTableView.Nodes.Count > 0) ? _treeTableView.Nodes[0] : null); treeTableViewNode != null; treeTableViewNode = treeTableViewNode.NextVisibleNode)
			{
				if (treeTableViewNode.NextVisibleNode != null)
				{
					treeTableViewNode.Selected = true;
				}
			}
		}
		finally
		{
			_treeTableView.EndUpdate();
		}
	}

	private void SetCategoryCheckBox(string stCategory)
	{
		MenuButtonItem[] allCategoryItems = AllCategoryItems;
		foreach (MenuButtonItem menuButtonItem in allCategoryItems)
		{
			if (menuButtonItem.Text.Equals(stCategory) || (menuButtonItem.Text.Equals(Strings.PropertyControl_Show_AllCategories) && string.IsNullOrEmpty(stCategory)))
			{
				menuButtonItem.Checked = true;
			}
			else
			{
				menuButtonItem.Checked = false;
			}
		}
	}

	private void SetColumnWidths()
	{
		ListView.ColumnHeaderCollection columns = _treeTableView.Columns;
		_nColumnWidths = new int[columns.Count];
		for (int i = 0; i < _nColumnWidths.Length; i++)
		{
			_nColumnWidths[i] = columns[i].Width;
		}
	}

	public void SetEditPositionOffset(IPropertyNode node, int nIndex, long lPositionOffset, bool bCancelEdit)
	{
		if (node != null)
		{
			IPropertyNode modelNode = _model.GetModelNode(node);
			if (modelNode != null)
			{
				TreeTableViewNode viewNode = _treeTableView.GetViewNode((ITreeTableNode)modelNode);
				_treeTableView.SetEditPositionOffset(viewNode, nIndex, lPositionOffset, bCancelEdit);
			}
			else if (bCancelEdit)
			{
				_treeTableView.SetEditPositionOffset(null, 0, 0L, bCancelEdit);
			}
		}
		else if (bCancelEdit)
		{
			_treeTableView.SetEditPositionOffset(null, 0, 0L, bCancelEdit);
		}
	}

	private void ShowAllCategories()
	{
		SortByCategory = "";
		LoadProperties(bCancelEdit: false);
		UpdateColumnWidths();
	}

	private void ShowPrevCategory()
	{
		SortByCategory = _stPrevCategory;
		LoadProperties(bCancelEdit: false);
		UpdateColumnWidths();
	}

	private void StoreExpandedNodes()
	{
		if (!_bInRestoreExpandedNodes && _treeTableView.Nodes.Count != 0)
		{
			List<string> list = new List<string>();
			CollectExpandedNodes(_treeTableView.Nodes, list);
			string[] array = list.ToArray();
			string qualifiedNodeName = GetQualifiedNodeName(_treeTableView.TopNode);
			bool flag = true;
			IPropertyModelProvider2 propertyModelProvider = _modelProvider as IPropertyModelProvider2;
			IPropertyModelProvider4 propertyModelProvider2 = _modelProvider as IPropertyModelProvider4;
			if (propertyModelProvider != null && Guid.Empty != propertyModelProvider.PersistenceGuid)
			{
				flag = false;
				propertyModelProvider.SetExpandedNodes(propertyModelProvider.PersistenceGuid, array);
				propertyModelProvider2?.SetTopmostNode(propertyModelProvider.PersistenceGuid, qualifiedNodeName);
			}
			if (flag)
			{
				_tempExpandedNodes = array;
			}
		}
	}

	private void StoreSelectedNodes()
	{
		if (_bInRestoreSelectedNodes || _treeTableView.Nodes.Count == 0)
		{
			return;
		}
		List<SelectedNode> list = new List<SelectedNode>();
		foreach (TreeTableViewNode selectedNode in _treeTableView.SelectedNodes)
		{
			string text = AddUniqueNodeIdToList(selectedNode, null);
			if (!string.IsNullOrEmpty(text))
			{
				PropertyNode propertyNode = _treeTableView.GetModelNode(selectedNode) as PropertyNode;
				list.Add(new SelectedNode(text, propertyNode.ChildCount));
			}
		}
		_tempSelectedNodes = list.ToArray();
	}

	private void UpdateColumnWidths()
	{
		if (!base.IsHandleCreated)
		{
			return;
		}
		try
		{
			_treeTableView.BeginUpdate();
			_ = _treeTableView.Columns;
			if (_nColumnWidths == null || _nColumnWidths.Length == 0)
			{
				AssignColumnWidths(_treeTableView.Width / 3);
				SetColumnWidths();
			}
			else
			{
				AssignColumnWidths(_nColumnWidths[0]);
			}
		}
		finally
		{
			_treeTableView.EndUpdate();
		}
	}

	public void UpdateModel()
	{
		try
		{
			_treeTableView.BeginUpdate();
			LoadProperties(bCancelEdit: false);
			UpdateColumnWidths();
			ReloadCommandBar();
		}
		finally
		{
			_treeTableView.EndUpdate();
		}
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
		System.ComponentModel.ComponentResourceManager resources = new System.ComponentModel.ComponentResourceManager(typeof(Inovance.InoPro.InoControls.PropertyControl));
		this._panelDescription = new System.Windows.Forms.Panel();
		this._groupBoxDesciption = new System.Windows.Forms.GroupBox();
		this._labelDescription = new System.Windows.Forms.Label();
		this._toolBar = new TD.SandBar.ToolBar();
		this._filterMenuItem = new TD.SandBar.DropDownMenuItem();
		this._sortByMenuItem = new TD.SandBar.DropDownMenuItem();
		this._sortByTypeMenuItem = new TD.SandBar.MenuButtonItem();
		this._sortByNameMenuItem = new TD.SandBar.MenuButtonItem();
		this._sortOrderMenuItem = new TD.SandBar.DropDownMenuItem();
		this._sortAscendingMenuItem = new TD.SandBar.MenuButtonItem();
		this._sortDescendingMenuItem = new TD.SandBar.MenuButtonItem();
		this._expertButtonItem = new TD.SandBar.ButtonItem();
		this._treeTableView = new Inovance.InoPro.InoControls.TreeTableView();
		this._panelDescription.SuspendLayout();
		this._groupBoxDesciption.SuspendLayout();
		base.SuspendLayout();
		this._panelDescription.Controls.Add(this._groupBoxDesciption);
		resources.ApplyResources(this._panelDescription, "_panelDescription");
		this._panelDescription.Name = "_panelDescription";
		this._groupBoxDesciption.Controls.Add(this._labelDescription);
		resources.ApplyResources(this._groupBoxDesciption, "_groupBoxDesciption");
		this._groupBoxDesciption.Name = "_groupBoxDesciption";
		this._groupBoxDesciption.TabStop = false;
		resources.ApplyResources(this._labelDescription, "_labelDescription");
		this._labelDescription.Name = "_labelDescription";
		this._toolBar.Guid = new System.Guid("37f86d71-d28e-48b0-923a-d41185de10f3");
		TD.SandBar.ToolbarItemBase[] items = new TD.SandBar.ToolbarItemBase[4] { this._filterMenuItem, this._sortByMenuItem, this._sortOrderMenuItem, this._expertButtonItem };
		this._toolBar.Items.AddRange(items);
		resources.ApplyResources(this._toolBar, "_toolBar");
		this._toolBar.Name = "_toolBar";
		this._toolBar.Overflow = TD.SandBar.ToolBarOverflow.Wrap;
		this._toolBar.Renderer = new TD.SandBar.WhidbeyRenderer();
		this._filterMenuItem.Icon = (System.Drawing.Icon)resources.GetObject("_filterMenuItem.Icon");
		resources.ApplyResources(this._filterMenuItem, "_filterMenuItem");
		this._sortByMenuItem.BeginGroup = true;
		this._sortByMenuItem.Icon = (System.Drawing.Icon)resources.GetObject("_sortByMenuItem.Icon");
		TD.SandBar.ToolbarItemBase[] items2 = new TD.SandBar.ToolbarItemBase[2] { this._sortByTypeMenuItem, this._sortByNameMenuItem };
		this._sortByMenuItem.Items.AddRange(items2);
		resources.ApplyResources(this._sortByMenuItem, "_sortByMenuItem");
		this._sortByMenuItem.BeforePopup += new TD.SandBar.MenuItemBase.BeforePopupEventHandler(OnSortByMenuItemBeforePopup);
		resources.ApplyResources(this._sortByTypeMenuItem, "_sortByTypeMenuItem");
		this._sortByTypeMenuItem.Activate += new System.EventHandler(OnSortByType);
		resources.ApplyResources(this._sortByNameMenuItem, "_sortByNameMenuItem");
		this._sortByNameMenuItem.Activate += new System.EventHandler(OnSortByName);
		this._sortOrderMenuItem.Icon = (System.Drawing.Icon)resources.GetObject("_sortOrderMenuItem.Icon");
		TD.SandBar.ToolbarItemBase[] items3 = new TD.SandBar.ToolbarItemBase[2] { this._sortAscendingMenuItem, this._sortDescendingMenuItem };
		this._sortOrderMenuItem.Items.AddRange(items3);
		resources.ApplyResources(this._sortOrderMenuItem, "_sortOrderMenuItem");
		this._sortOrderMenuItem.BeforePopup += new TD.SandBar.MenuItemBase.BeforePopupEventHandler(OnSortOrderMenuItemBeforePopup);
		resources.ApplyResources(this._sortAscendingMenuItem, "_sortAscendingMenuItem");
		this._sortAscendingMenuItem.Activate += new System.EventHandler(OnSortAscending);
		resources.ApplyResources(this._sortDescendingMenuItem, "_sortDescendingMenuItem");
		this._sortDescendingMenuItem.Activate += new System.EventHandler(OnSortDescending);
		this._expertButtonItem.Icon = (System.Drawing.Icon)resources.GetObject("_expertButtonItem.Icon");
		resources.ApplyResources(this._expertButtonItem, "_expertButtonItem");
		this._expertButtonItem.Activate += new System.EventHandler(_expertButtonItem_Activate);
		this._treeTableView.BackColor = System.Drawing.SystemColors.Window;
		this._treeTableView.BorderStyle = System.Windows.Forms.BorderStyle.FixedSingle;
		resources.ApplyResources(this._treeTableView, "_treeTableView");
		this._treeTableView.DoNotShrinkColumnsAutomatically = false;
		this._treeTableView.ForceFocusOnClick = false;
		this._treeTableView.GridLines = true;
		this._treeTableView.HeaderStyle = System.Windows.Forms.ColumnHeaderStyle.Nonclickable;
		this._treeTableView.HideSelection = true;
		this._treeTableView.ImmediateEdit = true;
		this._treeTableView.Indent = 20;
		this._treeTableView.KeepColumnWidthsAdjusted = false;
		this._treeTableView.Model = null;
		this._treeTableView.MultiSelect = true;
		this._treeTableView.Name = "_treeTableView";
		this._treeTableView.OpenEditOnDblClk = true;
		this._treeTableView.ReadOnly = false;
		this._treeTableView.Scrollable = true;
		this._treeTableView.ShowLines = false;
		this._treeTableView.ShowPlusMinus = true;
		this._treeTableView.ShowRootLines = true;
		this._treeTableView.SelectionChanged += new System.EventHandler(OnTreeTableViewSelectionChanged);
		this._treeTableView.AfterCollapse += new Inovance.InoPro.InoControls.TreeTableViewEventHandler(OnTreeTableViewAfterCollapse);
		this._treeTableView.AfterExpand += new Inovance.InoPro.InoControls.TreeTableViewEventHandler(OnTreeTableViewAfterExpand);
		this._treeTableView.Scroll += new System.EventHandler(OnTreeTableViewScroll);
		this._treeTableView.SizeChanged += new System.EventHandler(OnTreeTableViewSizeChanged);
		this._treeTableView.Paint += new System.Windows.Forms.PaintEventHandler(OnTreeTableViewPaint);
		base.Controls.Add(this._treeTableView);
		base.Controls.Add(this._toolBar);
		base.Controls.Add(this._panelDescription);
		resources.ApplyResources(this, "$this");
		base.Name = "PropertyControl";
		this._panelDescription.ResumeLayout(false);
		this._groupBoxDesciption.ResumeLayout(false);
		base.ResumeLayout(false);
	}
}
