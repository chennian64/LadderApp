namespace _3S.CoDeSys.NWLEditor;

public class IdPosition
{
	private long _lId;

	private Pos _pos;

	public long Id => _lId;

	public Pos Pos => _pos;

	public IdPosition(long lId, Pos pos)
	{
		_lId = lId;
		_pos = pos;
	}
}
