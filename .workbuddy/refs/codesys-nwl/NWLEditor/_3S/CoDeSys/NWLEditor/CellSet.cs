using System.Drawing;

namespace _3S.CoDeSys.NWLEditor;

internal class CellSet : IHasOnlineValue
{
	public int iStartIndex;

	public int iEndIndex;

	private NWLConnectionCell _connectionCell;

	public Rectangle r;

	public int yConnect;

	private INWLOnlineValue _online;

	public NWLConnectionCell ConnectionCell
	{
		get
		{
			return _connectionCell;
		}
		set
		{
			_connectionCell = value;
		}
	}

	public INWLOnlineValue Online
	{
		get
		{
			return _online;
		}
		set
		{
			_online = value;
		}
	}
}
