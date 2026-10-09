using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class LegacyBranchInfo
{
	public string _stName;

	public int _index;

	public LList<IOperand> _opFrom = new LList<IOperand>();

	public IOperand _iopTo;

	public string _stReplaceOperand;

	public IBoxTree _ibtSource;

	public LList<IBoxTree> _ibtDestination = new LList<IBoxTree>();

	public long _idSourceNetworkItem;

	public int _iSourceSubnetwork;

	private LList<int> _nDestinations = new LList<int>();

	public int[] Destinations => _nDestinations.ToArray();

	public void AddDestination(int i)
	{
		_nDestinations.Add(i);
	}
}
