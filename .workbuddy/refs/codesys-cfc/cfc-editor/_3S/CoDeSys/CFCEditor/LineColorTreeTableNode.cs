using System;
using System.Drawing;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.CFCEditor;

internal class LineColorTreeTableNode : ITreeTableNode
{
	private LineColorModel _model;

	private TypeClass _type;

	private Color _color;

	internal TypeClass Type => _type;

	internal Color Color => _color;

	public int ChildCount => 0;

	public bool HasChildren => false;

	public ITreeTableNode Parent => null;

	internal LineColorTreeTableNode(LineColorModel model, TypeClass type, Color color)
	{
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		if (model == null)
		{
			throw new ArgumentNullException("model");
		}
		_model = model;
		_type = type;
		_color = color;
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
			0 => ((object)(TypeClass)(ref _type)).ToString(), 
			1 => _color, 
			_ => throw new ArgumentOutOfRangeException("nColumnIndex"), 
		};
	}

	public bool IsEditable(int nColumnIndex)
	{
		return nColumnIndex == 1;
	}

	public void SetValue(int nColumnIndex, object value)
	{
		if (nColumnIndex != 1)
		{
			throw new InvalidOperationException("This cell is read-only.");
		}
		_color = (Color)value;
		_model.RaiseChanged(new TreeTableModelEventArgs(null, -1, this));
	}

	public void SwapChildren(int nIndex1, int nIndex2)
	{
		throw new ArgumentOutOfRangeException("nIndex1");
	}
}
