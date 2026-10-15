#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class SetResetRefAction : AbstractAction
{
	private long _nItemId;

	private SetResetRef _oldSetResetRef;

	private SetResetRef _newSetResetRef;

	public override string Description => string.Empty;

	public SetResetRefAction(IHost host, long nItemId, SetResetRef setResetRef)
		: base(host)
	{
		//IL_0054: Unknown result type (might be due to invalid IL or missing references)
		//IL_0059: Unknown result type (might be due to invalid IL or missing references)
		//IL_004c: Unknown result type (might be due to invalid IL or missing references)
		//IL_005e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0064: Unknown result type (might be due to invalid IL or missing references)
		//IL_0065: Unknown result type (might be due to invalid IL or missing references)
		_nItemId = nItemId;
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
		Debug.Assert(val != null);
		Debug.Assert(val.HasSetReset);
		_oldSetResetRef = (SetResetRef)((val is ICFCPin2) ? ((ICFCPin2)val).SetResetRef : val.SetReset);
		_newSetResetRef = setResetRef;
	}

	public override object Undo()
	{
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCItem obj2 = ((obj is ICFCPin) ? obj : null);
		Debug.Assert(obj2 != null);
		Debug.Assert(((ICFCPin)obj2).HasSetReset);
		SetSetResetRef((ICFCPin)(object)obj2, _oldSetResetRef);
		return new long[1] { _nItemId };
	}

	public override object Redo()
	{
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCItem obj2 = ((obj is ICFCPin) ? obj : null);
		Debug.Assert(obj2 != null);
		Debug.Assert(((ICFCPin)obj2).HasSetReset);
		SetSetResetRef((ICFCPin)(object)obj2, _newSetResetRef);
		return new long[1] { _nItemId };
	}

	private static void SetSetResetRef(ICFCPin pin, SetResetRef ssr)
	{
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Invalid comparison between Unknown and I4
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		if (pin is ICFCPin2)
		{
			((ICFCPin2)pin).SetResetRef = ssr;
		}
		else if ((int)ssr != 3)
		{
			pin.SetReset = (SetReset)ssr;
		}
	}
}
