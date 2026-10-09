using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

internal class InputPin : AbstractPin
{
	private IBoxTree _ibtInput;

	private IFlags2 _inputPinFlags;

	public IFlags2 InputFlag => _inputPinFlags;

	public IBoxTree InputTree => _ibtInput;

	public bool En => (base.PinAttribute & PinAttribute.En) > PinAttribute.None;

	public bool ConnectedToBranch
	{
		get
		{
			if (_ibtInput is IBoxTreeDemux)
			{
				IBoxTree ibtInput = _ibtInput;
				return ((IBoxTreeDemux)((ibtInput is IBoxTreeDemux) ? ibtInput : null)).Input == null;
			}
			return false;
		}
	}

	public InputPin(string stName)
	{
		_stName = stName;
		_bInput = true;
	}

	public InputPin(string stName, string stType, string stHint, int nIndex, IBoxTree ibtInput, IFlags2 inputPinFlags)
		: this(stName)
	{
		_stType = stType;
		_stHint = stHint;
		_ibtInput = ibtInput;
		_nIndex = nIndex;
		_inputPinFlags = inputPinFlags;
	}
}
