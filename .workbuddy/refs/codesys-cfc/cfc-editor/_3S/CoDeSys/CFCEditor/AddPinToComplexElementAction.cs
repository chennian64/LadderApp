#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class AddPinToComplexElementAction : AbstractAction
{
	private long _nItemId;

	private int _nIndex;

	private PinDirection _direction;

	private ICFCPin _pin;

	private ICFCText _text;

	private bool _bExtensiblePin;

	public override string Description => string.Empty;

	public AddPinToComplexElementAction(IHost host, long itemId, int nIndex, PinDirection direction, bool bExtensiblePin = false, string stDefaultText = "")
		: base(host)
	{
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		//IL_0024: Unknown result type (might be due to invalid IL or missing references)
		//IL_0036: Expected I4, but got Unknown
		_nItemId = itemId;
		_nIndex = nIndex;
		_direction = direction;
		PinDirection direction2 = _direction;
		switch ((int)direction2)
		{
		default:
			_pin = APEnvironment.CreateCFCInputPin();
			break;
		case 1:
			_pin = APEnvironment.CreateCFCOutputPin();
			break;
		case 2:
			_pin = APEnvironment.CreateCFCInOutPin();
			break;
		}
		_bExtensiblePin = bExtensiblePin;
		Debug.Assert(_pin != null);
		AssignPageId((ICFCItem)(object)_pin);
		_text = APEnvironment.CreateCFCText();
		_text.Text = stDefaultText;
		_text.Modifiable = false;
		Debug.Assert(_text != null);
	}

	public override object Undo()
	{
		//IL_002a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Unknown result type (might be due to invalid IL or missing references)
		//IL_0038: Invalid comparison between Unknown and I4
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		Debug.Assert(val != null);
		if ((int)_direction == 0 || (int)_direction == 2)
		{
			val.Inputs.RemoveAt(_nIndex);
			val.Texts.RemoveAt(_nIndex);
		}
		else
		{
			val.Outputs.RemoveAt(_nIndex);
			val.Texts.RemoveAt(val.Inputs.Count + _nIndex);
		}
		return new long[1] { _nItemId };
	}

	public override object Redo()
	{
		//IL_0069: Unknown result type (might be due to invalid IL or missing references)
		//IL_0071: Unknown result type (might be due to invalid IL or missing references)
		//IL_0077: Invalid comparison between Unknown and I4
		//IL_004a: Unknown result type (might be due to invalid IL or missing references)
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		ICFCItem obj = modifiableImplementationObject.Find(_nItemId);
		ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
		Debug.Assert(val != null);
		ICFCPin val2 = AbstractAction.CreateCloneOfPrototypeItem<ICFCPin>(_pin, modifiableImplementationObject, bAlwaysAssignNewIds: false);
		if (_bExtensiblePin && val2 is ICFCExtensiblePin)
		{
			((ICFCExtensiblePin)val2).IsExtensiblePin = _bExtensiblePin;
		}
		ICFCText val3 = AbstractAction.CreateCloneOfPrototypeItem<ICFCText>(_text, modifiableImplementationObject, bAlwaysAssignNewIds: false);
		if ((int)_direction == 0 || (int)_direction == 2)
		{
			val.Inputs.Insert(_nIndex, (ICFCItem)(object)val2);
			val.Texts.Insert(_nIndex, (ICFCItem)(object)val3);
		}
		else
		{
			val.Outputs.Insert(_nIndex, (ICFCItem)(object)val2);
			val.Texts.Insert(val.Inputs.Count + _nIndex, (ICFCItem)(object)val3);
		}
		return new long[1] { ((ICFCItem)_pin).Id };
	}
}
