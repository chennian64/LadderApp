#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class SetExtensibleInputsAction : AbstractAction
{
	private long _nItemId;

	private bool _bOldValue;

	private bool _bNewValue;

	public override string Description => string.Empty;

	public SetExtensibleInputsAction(IHost host, long boxId, bool bContainsExtensibleInputs)
		: base(host)
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		ICFCElement5 val = (ICFCElement5)((modifiableImplementationObject != null) ? /*isinst with value type is only supported in some contexts*/: null);
		if (val == null)
		{
			throw new ArgumentNullException("box");
		}
		_nItemId = ((ICFCItem)val).Id;
		_bOldValue = val.ContainsExtensibleInputs;
		_bNewValue = bContainsExtensibleInputs;
	}

	public override object Undo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCElement5 val = (ICFCElement5)(object)((obj is ICFCElement5) ? obj : null);
		Debug.Assert(val != null);
		val.ContainsExtensibleInputs = _bOldValue;
		return new long[1] { ((ICFCItem)val).Id };
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCElement5 val = (ICFCElement5)(object)((obj is ICFCElement5) ? obj : null);
		Debug.Assert(val != null);
		val.ContainsExtensibleInputs = _bNewValue;
		return new long[1] { ((ICFCItem)val).Id };
	}
}
