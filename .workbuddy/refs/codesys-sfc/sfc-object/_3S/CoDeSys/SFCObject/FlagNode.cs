using System;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.SFCObject;

internal class FlagNode : ITreeTableNode
{
	protected FlagsTreeModel _model;

	private int _idx = -1;

	public bool HasChildren => false;

	public int ChildCount => 0;

	public ITreeTableNode Parent => null;

	public FlagNode(FlagsTreeModel model, int idx)
	{
		_model = model;
		_idx = idx;
	}

	public ITreeTableNode GetChild(int nIndex)
	{
		throw new InvalidOperationException("No children are defined for this kind of node");
	}

	public int GetIndex(ITreeTableNode node)
	{
		return -1;
	}

	public void SwapChildren(int nIndex1, int nIndex2)
	{
		throw new InvalidOperationException("No children are defined for this kind of node");
	}

	public bool IsEditable(int nColumnIndex)
	{
		if (nColumnIndex == 0 || nColumnIndex == 2)
		{
			return true;
		}
		return false;
	}

	public object GetValue(int nColumnIndex)
	{
		return nColumnIndex switch
		{
			0 => _model.Provider[_idx].Use, 
			1 => _model.Provider[_idx].Variable, 
			2 => _model.Provider[_idx].Declare, 
			3 => _model.Provider[_idx].Description, 
			_ => string.Empty, 
		};
	}

	public void SetValue(int nColumnIndex, object value)
	{
		bool flag = false;
		switch (nColumnIndex)
		{
		case 0:
			_model.Provider[_idx].Use = (bool)value;
			flag = true;
			break;
		case 2:
			_model.Provider[_idx].Declare = (bool)value;
			flag = true;
			break;
		}
		if (flag)
		{
			_model.RaiseChanged(this);
		}
	}
}
