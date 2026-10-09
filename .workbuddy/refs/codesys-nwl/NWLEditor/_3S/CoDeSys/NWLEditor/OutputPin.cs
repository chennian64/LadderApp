using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

internal class OutputPin : AbstractPin
{
	private IOperand _iopOutput;

	private GfxCell _cellOutput;

	public IOperand OutputOperand => _iopOutput;

	public GfxCell OutputCell
	{
		get
		{
			return _cellOutput;
		}
		set
		{
			_cellOutput = value;
		}
	}

	public bool MainOutputPin => (base.PinAttribute & PinAttribute.MainOutput) > PinAttribute.None;

	public bool Eno => (base.PinAttribute & PinAttribute.Eno) > PinAttribute.None;

	public OutputPin(string stName)
	{
		_stName = stName;
		_bInput = false;
	}

	public OutputPin(string stName, string stType, string stHint, int nIndex, IOperand iopOutput)
		: this(stName)
	{
		_stType = stType;
		_stHint = stHint;
		_iopOutput = iopOutput;
		_nIndex = nIndex;
	}
}
