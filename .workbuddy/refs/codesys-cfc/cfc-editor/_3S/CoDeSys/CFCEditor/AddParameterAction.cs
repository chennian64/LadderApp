#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class AddParameterAction : AbstractAction
{
	private long _nItemId;

	private ICFCParameter _parameter;

	private bool _bPreparedParameter;

	public override string Description => string.Empty;

	public AddParameterAction(IHost host, long elementId, ICFCParameter parameter, bool bPreparedParameter)
		: base(host)
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		ICFCElement val = (ICFCElement)((modifiableImplementationObject != null) ? /*isinst with value type is only supported in some contexts*/: null);
		if (val == null)
		{
			throw new ArgumentNullException("element");
		}
		if (parameter == null)
		{
			throw new ArgumentNullException("parameter");
		}
		_nItemId = ((ICFCItem)val).Id;
		_parameter = parameter;
		_bPreparedParameter = bPreparedParameter;
		AssignPageId((ICFCItem)(object)parameter);
	}

	public override object Undo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCElement4 val = (ICFCElement4)(object)((obj is ICFCElement4) ? obj : null);
		Debug.Assert(val != null);
		if (_bPreparedParameter)
		{
			val.PreparedParameters.Remove((ICFCItem)(object)_parameter);
		}
		else
		{
			((ICFCElement)val).Parameters.Remove((ICFCItem)(object)_parameter);
		}
		return new long[1] { _nItemId };
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCElement4 val = (ICFCElement4)(object)((obj is ICFCElement4) ? obj : null);
		Debug.Assert(val != null);
		ICFCParameter val2 = AbstractAction.CreateCloneOfPrototypeItem<ICFCParameter>(_parameter, modifiableImplementationObject, bAlwaysAssignNewIds: false);
		if (_bPreparedParameter)
		{
			if (val.PreparedParameters == null)
			{
				val.PreparedParameters = APEnvironment.CreateCFCItemList();
			}
			val.PreparedParameters.Add((ICFCItem)(object)val2);
		}
		else
		{
			((ICFCElement)val).Parameters.Add((ICFCItem)(object)val2);
		}
		return new long[1] { _nItemId };
	}
}
