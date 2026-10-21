using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common;

internal abstract class AlarmObjectTreeTableNode
{
	public bool HasChildren => false;

	public int ChildCount => 0;

	public ITreeTableNode Parent => null;

	public ITreeTableNode GetChild(int nIndex)
	{
		return null;
	}

	public void SwapChildren(int nIndex1, int nIndex2)
	{
	}
}
