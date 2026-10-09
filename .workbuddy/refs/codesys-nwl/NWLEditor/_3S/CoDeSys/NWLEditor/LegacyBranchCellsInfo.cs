using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class LegacyBranchCellsInfo : IHasOnlineValue
{
	public string _stName;

	public bool _bSafe;

	public LList<GfxCell> _listCellsTo = new LList<GfxCell>();

	public GfxCell _cellFrom;

	private INWLOnlineValue _online;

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
