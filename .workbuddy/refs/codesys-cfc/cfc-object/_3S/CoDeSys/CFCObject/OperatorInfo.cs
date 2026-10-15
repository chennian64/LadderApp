namespace _3S.CoDeSys.CFCObject;

internal class OperatorInfo
{
	private string _stName;

	private bool _bInfix;

	private int _nMinInputPinCount;

	private int _nMaxInputPinCount;

	public string Name => _stName;

	public bool Infix => _bInfix;

	public int MinInputPinCount => _nMinInputPinCount;

	public int MaxInputPinCount => _nMaxInputPinCount;

	public OperatorInfo(string stName, bool bInfix, int nMinInputPinCount, int nMaxInputPinCount)
	{
		_stName = stName;
		_bInfix = bInfix;
		_nMinInputPinCount = nMinInputPinCount;
		_nMaxInputPinCount = nMaxInputPinCount;
	}
}
