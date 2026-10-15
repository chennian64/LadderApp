using System;
using System.Collections.Generic;
using System.Drawing;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class SectionNode : IParameterTreeNode, ITreeTableNode
{
	private LList<IParameterTreeNode> _childNodes = new LList<IParameterTreeNode>();

	private ITreeTableNode _parent;

	private ITreeTableModel _model;

	private string _stName;

	private static readonly Image s_image = Bitmap.FromHicon(((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(typeof(SectionNode), "_3S.CoDeSys.CFCEditor.Resources.SectionSmall.ico").Handle);

	public string Name => _stName;

	public int ChildCount => _childNodes.Count;

	public bool HasChildren => _childNodes.Count > 0;

	public ITreeTableNode Parent => _parent;

	public IList<IParameterTreeNode> ChildNodes => _childNodes;

	public SectionNode(ITreeTableModel model, ITreeTableNode parent, string stName)
	{
		_parent = parent;
		_stName = stName;
		_model = model;
	}

	public void AddChildNode(IParameterTreeNode childNode)
	{
		if (childNode == null)
		{
			throw new ArgumentNullException("childNode");
		}
		int count = _childNodes.Count;
		_childNodes.Add(childNode);
		_model.RaiseInserted(new TreeTableModelEventArgs(this, count, childNode));
	}

	public ITreeTableNode GetChild(int nIndex)
	{
		return _childNodes[nIndex];
	}

	public int GetIndex(ITreeTableNode node)
	{
		return _childNodes.IndexOf(node as IParameterTreeNode);
	}

	public object GetValue(int nColumnIndex)
	{
		if (nColumnIndex == 0)
		{
			return new IconLabelTreeTableViewCellData(s_image, _stName);
		}
		return string.Empty;
	}

	public bool IsEditable(int nColumnIndex)
	{
		return false;
	}

	public void SetValue(int nColumnIndex, object value)
	{
		throw new InvalidOperationException("This node is read-only.");
	}

	public void SwapChildren(int nIndex1, int nIndex2)
	{
		IParameterTreeNode value = _childNodes[nIndex1];
		_childNodes[nIndex1] = _childNodes[nIndex2];
		_childNodes[nIndex2] = value;
	}

	public int CompareTo(IParameterTreeNode otherNode, int sortColumn)
	{
		if (otherNode == null)
		{
			throw new ArgumentNullException("otherNode");
		}
		if (otherNode is SectionNode)
		{
			return string.Compare(Name, (otherNode as SectionNode).Name, ignoreCase: true);
		}
		if (otherNode is ParameterNode)
		{
			return string.Compare(Name, ((otherNode as ParameterNode).GetValue(0) as IconLabelTreeTableViewCellData).Label.ToString(), ignoreCase: true);
		}
		return 0;
	}
}
