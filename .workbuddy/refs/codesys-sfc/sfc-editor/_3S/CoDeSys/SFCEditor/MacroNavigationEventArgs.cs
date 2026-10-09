namespace _3S.CoDeSys.SFCEditor;

public class MacroNavigationEventArgs
{
	private long _id;

	private bool _bOut;

	public long Id => _id;

	public bool Out => _bOut;

	public MacroNavigationEventArgs(long id, bool bOut)
	{
		_id = id;
		_bOut = bOut;
	}
}
