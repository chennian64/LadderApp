using System;
using System.Collections;
using System.Collections.Generic;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class PropertyModel : AbstractTreeTableModel, IPropertyModel2, IPropertyModel, ITreeTableModel
{
	private bool _bInLoadSaveProperties;

	private bool _bReloadAll;

	private IPropertyComparer _comparer;

	private WeakMulticastDelegate _ehChanged;

	private WeakMulticastDelegate _ehDialogClosed;

	private IPropertyFilter _filter;

	private Hashtable _id2Node;

	private Hashtable _model2ProviderNode;

	private IPropertyModelProvider _provider;

	private Hashtable _provider2ModelNode;

	private IPropertyNode[] _rootNodes;

	private string _stName;

	private Hashtable _subsetNameTable;

	public string Name => _stName;

	public int NodeCount
	{
		get
		{
			if (_rootNodes == null)
			{
				return 0;
			}
			return _rootNodes.Length;
		}
	}

	public IPropertyModelProvider PropertyModelProvider
	{
		get
		{
			return _provider;
		}
		set
		{
			if (value != null && _provider != null && _provider != value)
			{
				_provider.ChangedProperties -= OnPropertiesChanged;
				_provider = null;
			}
			if (value != null && _provider == null)
			{
				_provider = value;
				_provider.ChangedProperties += OnPropertiesChanged;
			}
			if (_provider != null)
			{
				_comparer = _provider.PropertyComparer;
				_filter = _provider.PropertyFilter;
			}
			if (_comparer == null)
			{
				_comparer = new DefaultPropertyComparer();
			}
			if (_filter == null)
			{
				_filter = new DefaultPropertyFilter();
			}
		}
	}

	public bool SortAscending
	{
		get
		{
			return _comparer.SortAscending;
		}
		set
		{
			_bReloadAll = true;
			_comparer.SortAscending = value;
		}
	}

	public string SortByCategory
	{
		get
		{
			return _filter.SortByCategory;
		}
		set
		{
			_bReloadAll = true;
			_filter.SortByCategory = value;
		}
	}

	public bool SortByType
	{
		get
		{
			return _comparer.SortByType;
		}
		set
		{
			_bReloadAll = true;
			_comparer.SortByType = value;
		}
	}

	public event PropertyModelEventHandler ChangedProperties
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

	public event PropertyModelEventHandler DialogClosed
	{
		add
		{
			_ehDialogClosed = WeakMulticastDelegate.CombineUnique(_ehDialogClosed, value);
		}
		remove
		{
			_ehDialogClosed = WeakMulticastDelegate.Remove(_ehDialogClosed, value);
		}
	}

	public PropertyModel()
	{
		_provider2ModelNode = new Hashtable();
		_model2ProviderNode = new Hashtable();
		_id2Node = new Hashtable();
		_subsetNameTable = new Hashtable();
		_bReloadAll = true;
		_stName = "";
		_provider = null;
		if (_comparer == null)
		{
			_comparer = new DefaultPropertyComparer();
		}
		if (_filter == null)
		{
			_filter = new DefaultPropertyFilter();
		}
		base.UnderlyingModel.AddColumn(Strings.PropertyControl_Property, HorizontalAlignment.Left, GenericTreeTableViewRenderer.Control, TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		base.UnderlyingModel.AddColumn(Strings.PropertyControl_Value, HorizontalAlignment.Left, GenericTreeTableViewRenderer.Control, GenericTreeTableViewEditor.Control, bEditable: true);
	}

	public PropertyModel(IPropertyModelProvider provider)
	{
		_provider2ModelNode = new Hashtable();
		_model2ProviderNode = new Hashtable();
		_id2Node = new Hashtable();
		_subsetNameTable = new Hashtable();
		_bReloadAll = true;
		_stName = "";
		_provider = provider;
		if (_provider != null)
		{
			_provider.ChangedProperties += OnPropertiesChanged;
			_comparer = _provider.PropertyComparer;
			_filter = _provider.PropertyFilter;
		}
		if (_comparer == null)
		{
			_comparer = new DefaultPropertyComparer();
		}
		if (_filter == null)
		{
			_filter = new DefaultPropertyFilter();
		}
		base.UnderlyingModel.AddColumn(Strings.PropertyControl_Property, HorizontalAlignment.Left, GenericTreeTableViewRenderer.Control, TextBoxTreeTableViewEditor.TextBox, bEditable: false);
		base.UnderlyingModel.AddColumn(Strings.PropertyControl_Value, HorizontalAlignment.Left, GenericTreeTableViewRenderer.Control, GenericTreeTableViewEditor.Control, bEditable: true);
	}

	private void AddCategories(IPropertyNode node, ArrayList alCats)
	{
		if (!(node is ITreeTableNode treeTableNode))
		{
			throw new ArgumentException("The specified node must be an ITreeTableNode.");
		}
		AddCategoryOfNode(node, alCats);
		int childCount = node.ChildCount;
		for (int i = 0; i < childCount; i++)
		{
			if (treeTableNode.GetChild(i) is IPropertyNode node2)
			{
				AddCategories(node2, alCats);
			}
		}
	}

	private void AddCategoryOfNode(IPropertyNode node, ArrayList alCats)
	{
		if (node.PropertyItem == null || node.PropertyItem.Category == null || node.PropertyItem.Category.Length <= 0)
		{
			return;
		}
		char[] separator = new char[1] { '|' };
		string[] array = node.PropertyItem.Category.Split(separator);
		foreach (string text in array)
		{
			if (!alCats.Contains(text))
			{
				alCats.Add(text);
			}
		}
	}

	private void ClearChildNodes(ITreeTableNode parentNode)
	{
		for (int num = parentNode.ChildCount - 1; num >= 0; num--)
		{
			base.UnderlyingModel.RemoveRootNode(parentNode.GetChild(num));
		}
	}

	private void CreateNameTable(PropertyNode node)
	{
		if (_subsetNameTable.ContainsKey(node.Path))
		{
			int num = (int)_subsetNameTable[node.Path];
			num++;
			_subsetNameTable[node.Path] = num;
		}
		else
		{
			int num2 = 1;
			_subsetNameTable.Add(node.Path, num2);
		}
		int childCount = node.ChildCount;
		for (int i = 0; i < childCount; i++)
		{
			PropertyNode node2 = node.GetChild(i) as PropertyNode;
			CreateNameTable(node2);
		}
	}

	private PropertyNode CreateOrGetNode(PropertyNode parent, PropertyNode node)
	{
		if (!_provider2ModelNode.ContainsKey(node))
		{
			PropertyNode propertyNode = new PropertyNode(this, parent, node.PropertyItem, node.Id, node.SortFlag)
			{
				AdditionalFlag = node.AdditionalFlag
			};
			_provider2ModelNode[node] = propertyNode;
			_model2ProviderNode[propertyNode] = node;
			string qualifiedNodeName = GetQualifiedNodeName(parent, node);
			_id2Node[qualifiedNodeName] = propertyNode;
		}
		return GetNode(node);
	}

	public string[] GetCategories()
	{
		ArrayList arrayList = new ArrayList();
		if (_rootNodes != null)
		{
			IPropertyNode[] rootNodes = _rootNodes;
			foreach (IPropertyNode node in rootNodes)
			{
				AddCategories(node, arrayList);
			}
		}
		string[] array = new string[arrayList.Count];
		arrayList.CopyTo(array);
		return array;
	}

	public int GetInsertIndex(ITreeTableNode parentNode, PropertyNode childNode, string nodePath)
	{
		if (parentNode == null)
		{
			throw new ArgumentNullException("parentNode");
		}
		if (childNode == null)
		{
			throw new ArgumentNullException("childNode");
		}
		if (nodePath == null)
		{
			throw new ArgumentNullException("nodePath");
		}
		int childCount = parentNode.ChildCount;
		if (_subsetNameTable.Count > 0)
		{
			if (!_subsetNameTable.ContainsKey(nodePath))
			{
				return -1;
			}
			if ((int)_subsetNameTable[nodePath] != _rootNodes.Length)
			{
				return -1;
			}
		}
		if (_filter != null && _filter.Filter(childNode) == PropertyFilterType.HIDE)
		{
			return -1;
		}
		for (int i = 0; i < childCount; i++)
		{
			PropertyNode node = parentNode.GetChild(i) as PropertyNode;
			if (_comparer != null && _comparer.Compare(childNode, node) < 0)
			{
				return i;
			}
		}
		return childCount;
	}

	public IPropertyNode GetModelNode(IPropertyNode node)
	{
		return (IPropertyNode)_provider2ModelNode[node];
	}

	private PropertyNode GetNode(PropertyNode node)
	{
		return (PropertyNode)_provider2ModelNode[node];
	}

	public IPropertyNode GetNodeFromStringId(string stId)
	{
		return (IPropertyNode)_id2Node[stId];
	}

	private IEnumerable<string> GetNodesToExpand(IPropertyNode[] oldRootNodes, IPropertyNode[] newRootNodes)
	{
		LHashSet<string> lHashSet = new LHashSet<string>();
		bool flag = false;
		for (int i = 0; i < oldRootNodes.Length; i++)
		{
			PropertyTreeStructureComparisonResult propertyTreeStructureComparisonResult = new PropertyTreeStructureComparer(oldRootNodes[i]).Compare(newRootNodes[i]);
			if (Fun.IsEmpty(propertyTreeStructureComparisonResult.RemovedNodes))
			{
				flag = true;
				foreach (PropertyNode insertedNode in propertyTreeStructureComparisonResult.InsertedNodes)
				{
					lHashSet.Add(insertedNode.Id);
				}
				continue;
			}
			flag = false;
			break;
		}
		if (!flag)
		{
			return null;
		}
		return lHashSet;
	}

	private PropertyNode GetParentNode(PropertyNode parentNode)
	{
		if (parentNode == null)
		{
			return null;
		}
		return GetNode(parentNode);
	}

	public IPropertyNode GetProviderNode(IPropertyNode node)
	{
		return (IPropertyNode)_model2ProviderNode[node];
	}

	private string GetQualifiedNodeName(PropertyNode parent, PropertyNode node)
	{
		string text = node.Id;
		IPropertyItem propertyItem = node.PropertyItem;
		if (propertyItem != null)
		{
			text = propertyItem.Name;
		}
		if (parent == null)
		{
			return text;
		}
		return GetQualifiedNodeName(parent.ParentNode as PropertyNode, parent) + "." + text;
	}

	private void Insert(PropertyNode node)
	{
		PropertyNode parentNode = GetParentNode(node.Parent as PropertyNode);
		PropertyNode propertyNode = CreateOrGetNode(parentNode, node);
		int num = 0;
		if (parentNode != null)
		{
			num = GetInsertIndex(parentNode, propertyNode, node.Path);
			if (num >= 0)
			{
				parentNode.InsertChild(num, propertyNode);
			}
		}
		else
		{
			num = GetInsertIndex(base.Sentinel, propertyNode, node.Path);
			if (num >= 0)
			{
				base.UnderlyingModel.InsertRootNode(num, propertyNode);
			}
		}
		int childCount = node.ChildCount;
		for (int i = 0; i < childCount; i++)
		{
			PropertyNode node2 = node.GetChild(i) as PropertyNode;
			Insert(node2);
		}
	}

	public IEnumerable<string> Load()
	{
		IEnumerable<string> result = null;
		if (_bInLoadSaveProperties)
		{
			return result;
		}
		try
		{
			if (_provider != null)
			{
				_bInLoadSaveProperties = true;
				IPropertyNode[] propertyRootNodes = _provider.PropertyRootNodes;
				if (_rootNodes != null)
				{
					if (_rootNodes.Length != propertyRootNodes.Length)
					{
						_bReloadAll = true;
					}
					else
					{
						for (int i = 0; i < propertyRootNodes.Length; i++)
						{
							if (!_rootNodes[i].Equals(propertyRootNodes[i]))
							{
								_bReloadAll = true;
							}
						}
					}
				}
				else
				{
					_bReloadAll = true;
				}
				if (_bReloadAll)
				{
					ClearChildNodes(base.Sentinel);
					_provider2ModelNode.Clear();
					_model2ProviderNode.Clear();
					_id2Node.Clear();
					if (_rootNodes != null && _rootNodes.Length == propertyRootNodes.Length)
					{
						result = GetNodesToExpand(_rootNodes, propertyRootNodes);
					}
				}
				_rootNodes = propertyRootNodes;
				_subsetNameTable.Clear();
				if (_rootNodes.Length > 1)
				{
					for (int j = 0; j < _rootNodes.Length; j++)
					{
						PropertyNode propertyNode = _rootNodes[j] as PropertyNode;
						int childCount = propertyNode.ChildCount;
						for (int k = 0; k < childCount; k++)
						{
							PropertyNode node = propertyNode.GetChild(k) as PropertyNode;
							CreateNameTable(node);
						}
					}
				}
				if (_rootNodes.Length != 0 && _rootNodes[0] is PropertyNode propertyNode2)
				{
					_stName = propertyNode2.PropertyItem.Description;
					int childCount2 = propertyNode2.ChildCount;
					for (int l = 0; l < childCount2; l++)
					{
						PropertyNode propertyNode3 = propertyNode2.GetChild(l) as PropertyNode;
						if (_bReloadAll)
						{
							Insert(propertyNode3);
						}
						else
						{
							Merge(propertyNode3);
						}
					}
				}
				_bReloadAll = false;
			}
			else
			{
				ClearChildNodes(base.Sentinel);
				_provider2ModelNode.Clear();
				_model2ProviderNode.Clear();
				_id2Node.Clear();
				_rootNodes = null;
			}
			return result;
		}
		finally
		{
			_bInLoadSaveProperties = false;
		}
	}

	private void Merge(PropertyNode providerNode)
	{
		PropertyNode node = GetNode(providerNode);
		if (node != null)
		{
			Merge(node, providerNode);
			int childCount = providerNode.ChildCount;
			for (int i = 0; i < childCount; i++)
			{
				PropertyNode providerNode2 = providerNode.GetChild(i) as PropertyNode;
				Merge(providerNode2);
			}
		}
	}

	private void Merge(PropertyNode modelNode, PropertyNode providerNode)
	{
		if (modelNode.PropertyItem != providerNode.PropertyItem)
		{
			if (modelNode.PropertyItem.Name.Equals(providerNode.PropertyItem.Name) && providerNode.PropertyItem.DataObject != null && !providerNode.PropertyItem.Equals(modelNode.PropertyItem))
			{
				modelNode.PropertyItem = (PropertyItem)providerNode.PropertyItem.Clone();
				modelNode.RaiseValueChanged(bUpdateProvider: false);
			}
		}
		else
		{
			modelNode.RaiseValueChanged(bUpdateProvider: false);
		}
	}

	public virtual void OnDialogClosed(PropertyModelEventArgs e)
	{
		if (_ehDialogClosed != null)
		{
			object[] args = new object[2] { this, e };
			_ehDialogClosed.Invoke(args);
		}
	}

	public virtual void OnPropertiesChanged(PropertyModelEventArgs e)
	{
		if (_ehChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehChanged.Invoke(args);
		}
	}

	private void OnPropertiesChanged(object sender, PropertyModelEventArgs e)
	{
		if (e == null)
		{
			return;
		}
		IPropertyNode[] propertyNodes = e.PropertyNodes;
		ArrayList values = e.Values;
		for (int i = 0; i < propertyNodes.Length; i++)
		{
			PropertyNode propertyNode = (PropertyNode)propertyNodes[i];
			PropertyNode node = GetNode(propertyNode);
			if (node != null)
			{
				if (values.Count > i)
				{
					propertyNode.PropertyItem.DataObject = values[i];
				}
				Merge(node, propertyNode);
			}
		}
	}

	public void RaiseInserted(ITreeTableNode node)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		int num = -1;
		TreeTableModelEventArgs e = new TreeTableModelEventArgs(nChildIndex: (node.Parent == null) ? base.UnderlyingModel.Sentinel.GetIndex(node) : node.Parent.GetIndex(node), parent: node.Parent, child: node);
		RaiseInserted(e);
	}

	public void RaiseValueChanged(TreeTableModelEventArgs e, bool bUpdateProvider)
	{
		RaiseChanged(e);
		if (!(_provider != null && bUpdateProvider))
		{
			return;
		}
		IPropertyNode[] array = new IPropertyNode[_rootNodes.Length];
		ArrayList arrayList = new ArrayList();
		if (!(e.Child is IPropertyNode propertyNode) || _rootNodes.Length == 0)
		{
			return;
		}
		for (int i = 0; i < _rootNodes.Length; i++)
		{
			PropertyNode propertyNode2 = null;
			PropertyNode propertyNode3 = null;
			if (_subsetNameTable.Count > 0)
			{
				propertyNode2 = (PropertyNode)_model2ProviderNode[propertyNode];
				if (propertyNode2 == null)
				{
					propertyNode2 = (PropertyNode)propertyNode;
				}
				PropertyNode propertyNode4 = (PropertyNode)_rootNodes[i];
				int childCount = propertyNode4.ChildCount;
				for (int j = 0; j < childCount; j++)
				{
					propertyNode3 = (propertyNode4.GetChild(j) as PropertyNode).FindChildNodeByPath(propertyNode2.Path);
					if (propertyNode3 != null)
					{
						break;
					}
				}
			}
			else
			{
				propertyNode3 = (PropertyNode)_model2ProviderNode[propertyNode];
			}
			if (propertyNode.PropertyItem.ObjectWrapper != null)
			{
				arrayList.Add(propertyNode.PropertyItem.ObjectWrapper.StandardObject);
			}
			else
			{
				arrayList.Add(propertyNode.PropertyItem.DataObject);
			}
			if (propertyNode3 == null && propertyNode != null)
			{
				propertyNode3 = (PropertyNode)propertyNode;
			}
			array[i] = propertyNode3;
		}
		OnPropertiesChanged(new PropertyModelEventArgs(array, arrayList));
	}

	public void Reload()
	{
		_rootNodes = null;
	}
}
