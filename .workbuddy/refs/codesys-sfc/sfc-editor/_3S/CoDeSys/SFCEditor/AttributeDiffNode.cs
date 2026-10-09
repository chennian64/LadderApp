using System;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.SFCEditor;

internal class AttributeDiffNode : ITreeTableNode
{
	private IDiffItem _diffItem;

	private string _stAttributeDescription;

	private string _stLeftValue;

	private string _stRightValue;

	public IDiffItem DiffItem => _diffItem;

	public int ChildCount => 0;

	public bool HasChildren => false;

	public ITreeTableNode Parent => null;

	public AttributeDiffNode(IDiffItem diffItem, string stAttributeDescription, string stLeftValue, string stRightValue)
	{
		_diffItem = diffItem;
		_stAttributeDescription = stAttributeDescription;
		_stLeftValue = stLeftValue;
		_stRightValue = stRightValue;
	}

	public ITreeTableNode GetChild(int nIndex)
	{
		throw new ArgumentOutOfRangeException("nIndex");
	}

	public int GetIndex(ITreeTableNode node)
	{
		return -1;
	}

	public object GetValue(int nColumnIndex)
	{
		return nColumnIndex switch
		{
			0 => _stAttributeDescription, 
			1 => _stLeftValue, 
			2 => _stRightValue, 
			_ => throw new ArgumentOutOfRangeException("nColumnIndex"), 
		};
	}

	public bool IsEditable(int nColumnIndex)
	{
		return false;
	}

	public void SetValue(int nColumnIndex, object value)
	{
		throw new NotImplementedException();
	}

	public void SwapChildren(int nIndex1, int nIndex2)
	{
		throw new ArgumentOutOfRangeException("nIndex1");
	}
}
