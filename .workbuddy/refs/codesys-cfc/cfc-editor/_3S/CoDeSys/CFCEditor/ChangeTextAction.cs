#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class ChangeTextAction : AbstractAction
{
	private long _nItemId;

	private string _stOldText;

	private string _stNewText;

	private bool _bOldModifiable;

	private bool _bNewModifiable;

	public override string Description => string.Empty;

	public ChangeTextAction(IHost host, long itemId, string stNewText, bool bNewModifiable)
		: base(host)
	{
		Initialize(itemId, stNewText, bNewModifiable);
	}

	public ChangeTextAction(IHost host, long boxId, int nIndex, bool bInput, string stNewText, bool bNewModifiable)
		: base(host)
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		ICFCElement val = (ICFCElement)((modifiableImplementationObject != null) ? /*isinst with value type is only supported in some contexts*/: null);
		if (val == null)
		{
			throw new ArgumentNullException("box");
		}
		Initialize((!bInput) ? val.Texts[val.Inputs.Count + nIndex].Id : val.Texts[nIndex].Id, stNewText, bNewModifiable);
	}

	public ChangeTextAction(IHost host, long boxId, bool bInstance, string stNewText, bool bNewModifiable)
		: base(host)
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		ICFCElement val = (ICFCElement)((modifiableImplementationObject != null) ? /*isinst with value type is only supported in some contexts*/: null);
		if (val == null)
		{
			throw new ArgumentNullException("box");
		}
		Initialize(val.Texts[val.Inputs.Count + val.Outputs.Count + (bInstance ? 1 : 0)].Id, stNewText, bNewModifiable);
	}

	private void Initialize(long itemId, string stNewText, bool bNewModifiable)
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		ICFCText val = (ICFCText)((modifiableImplementationObject != null) ? /*isinst with value type is only supported in some contexts*/: null);
		if (val == null)
		{
			throw new ArgumentNullException("item");
		}
		if (stNewText == null)
		{
			throw new ArgumentNullException("stNewText");
		}
		_nItemId = ((ICFCItem)val).Id;
		_stOldText = val.Text;
		_stNewText = stNewText;
		_bOldModifiable = val.Modifiable;
		_bNewModifiable = bNewModifiable;
	}

	public override object Undo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCItem obj2 = ((obj is ICFCText) ? obj : null);
		Debug.Assert(obj2 != null);
		((ICFCText)obj2).Modifiable = true;
		((ICFCText)obj2).Text = _stOldText;
		((ICFCText)obj2).Modifiable = _bOldModifiable;
		return new long[1] { _nItemId };
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCItem obj2 = ((obj is ICFCText) ? obj : null);
		Debug.Assert(obj2 != null);
		((ICFCText)obj2).Modifiable = true;
		((ICFCText)obj2).Text = _stNewText;
		((ICFCText)obj2).Modifiable = _bNewModifiable;
		return new long[1] { _nItemId };
	}
}
