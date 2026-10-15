#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class SetKindOfCallAction : AbstractAction
{
	private long _nItemId;

	private KindOfCall _oldKindOfCall;

	private KindOfCall _newKindOfCall;

	public override string Description => string.Empty;

	public SetKindOfCallAction(IHost host, long boxId, KindOfCall newKindOfCall)
		: base(host)
	{
		//IL_003d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Unknown result type (might be due to invalid IL or missing references)
		//IL_0048: Unknown result type (might be due to invalid IL or missing references)
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		ICFCElement val = (ICFCElement)((modifiableImplementationObject != null) ? /*isinst with value type is only supported in some contexts*/: null);
		if (val == null)
		{
			throw new ArgumentNullException("box");
		}
		_nItemId = ((ICFCItem)val).Id;
		_oldKindOfCall = val.KindOfCall;
		_newKindOfCall = newKindOfCall;
	}

	public override object Undo()
	{
		//IL_002d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0043: Unknown result type (might be due to invalid IL or missing references)
		//IL_004e: Expected O, but got Unknown
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		Debug.Assert(val != null);
		val.KindOfCall = _oldKindOfCall;
		if (val != null && modifiableImplementationObject is ICFCRoutingImplementationObject)
		{
			Common.RemoveAllAssociatedConnectionsOutOfRoutingTable((ICFCRoutingImplementationObject)modifiableImplementationObject, val);
		}
		return new long[1] { ((ICFCItem)val).Id };
	}

	public override object Redo()
	{
		//IL_002d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0043: Unknown result type (might be due to invalid IL or missing references)
		//IL_004e: Expected O, but got Unknown
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		Debug.Assert(val != null);
		val.KindOfCall = _newKindOfCall;
		if (val != null && modifiableImplementationObject is ICFCRoutingImplementationObject)
		{
			Common.RemoveAllAssociatedConnectionsOutOfRoutingTable((ICFCRoutingImplementationObject)modifiableImplementationObject, val);
		}
		return new long[1] { ((ICFCItem)val).Id };
	}
}
