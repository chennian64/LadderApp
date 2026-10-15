#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class ChangeParameterAction : AbstractAction
{
	private long _nItemId;

	private string _stOldValue;

	private string _stNewValue;

	public override string Description => string.Empty;

	public ChangeParameterAction(IHost host, ICFCParameter parameter, string stNewValue, bool bPreparedParameter = false)
		: base(host)
	{
		if (parameter == null)
		{
			throw new ArgumentNullException("parameter");
		}
		_nItemId = ((ICFCItem)parameter).Id;
		_stOldValue = parameter.Value;
		_stNewValue = stNewValue;
	}

	public override object Undo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCItem obj2 = ((obj is ICFCParameter) ? obj : null);
		Debug.Assert(obj2 != null);
		((ICFCParameter)obj2).Value = _stOldValue;
		return new long[1] { _nItemId };
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCItem obj2 = ((obj is ICFCParameter) ? obj : null);
		Debug.Assert(obj2 != null);
		((ICFCParameter)obj2).Value = _stNewValue;
		return new long[1] { _nItemId };
	}
}
