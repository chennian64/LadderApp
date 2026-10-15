#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.CFCEditor;

internal class ChangeParameterDataAction : AbstractAction
{
	private long _nItemId;

	private IType _tOldType;

	private IType _tNewType;

	private string _stOldInitialValue;

	private string _stNewInitialValue;

	private string _stOldCategory;

	private string _stNewCategory;

	private string _stOldUnit;

	private string _stNewUnit;

	private string _stOldMin;

	private string _stNewMin;

	private string _stOldMax;

	private string _stNewMax;

	private bool _bPreparedParameter;

	public override string Description => string.Empty;

	public ChangeParameterDataAction(IHost host, ICFCParameter2 parameterToUpdate, ICFCParameter2 parameterNew, bool bPreparedParameter = false)
		: base(host)
	{
		if (parameterToUpdate == null)
		{
			throw new ArgumentNullException("parameterSetItemToUpdate");
		}
		if (parameterToUpdate == null)
		{
			throw new ArgumentNullException("parameterSetItemNew");
		}
		_nItemId = ((ICFCItem)parameterToUpdate).Id;
		_bPreparedParameter = bPreparedParameter;
		_tOldType = ((ICFCParameter)parameterToUpdate).Type;
		_stOldInitialValue = ((ICFCParameter)parameterToUpdate).InitialValue;
		_stOldCategory = parameterToUpdate.Category;
		_stOldUnit = parameterToUpdate.Unit;
		_stOldMin = parameterToUpdate.Min;
		_stOldMax = parameterToUpdate.Max;
		_tNewType = ((ICFCParameter)parameterNew).Type;
		_stNewInitialValue = ((ICFCParameter)parameterNew).InitialValue;
		_stNewCategory = parameterNew.Category;
		_stNewUnit = parameterNew.Unit;
		_stNewMin = parameterNew.Min;
		_stNewMax = parameterNew.Max;
	}

	public override object Undo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCItem obj2 = ((obj is ICFCParameter2) ? obj : null);
		Debug.Assert(obj2 != null);
		((ICFCParameter)obj2).Type = _tOldType;
		((ICFCParameter)obj2).InitialValue = _stOldInitialValue;
		((ICFCParameter2)obj2).Category = _stOldCategory;
		((ICFCParameter2)obj2).Unit = _stOldUnit;
		((ICFCParameter2)obj2).Min = _stOldMin;
		((ICFCParameter2)obj2).Max = _stOldMax;
		return new long[1] { _nItemId };
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCParameter2 val = (ICFCParameter2)(object)((obj is ICFCParameter2) ? obj : null);
		Debug.Assert(val != null);
		if ((((ICFCParameter)val).Type != null && _tNewType == null) || (((ICFCParameter)val).Type == null && _tNewType != null))
		{
			((ICFCParameter)val).Type = _tNewType;
		}
		else if (!((object)((ICFCParameter)val).Type).ToString().Equals(((object)_tNewType).ToString(), StringComparison.InvariantCultureIgnoreCase))
		{
			((ICFCParameter)val).Type = _tNewType;
		}
		((ICFCParameter)val).InitialValue = _stNewInitialValue;
		val.Category = _stNewCategory;
		val.Unit = _stNewUnit;
		val.Min = _stNewMin;
		val.Max = _stNewMax;
		return new long[1] { _nItemId };
	}
}
