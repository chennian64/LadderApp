using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCDiffItem : IDiffItem
{
	private ISFCElement _leftItem;

	private ISFCElement _rightItem;

	private DiffState _diffState;

	public object LeftItem
	{
		get
		{
			return _leftItem;
		}
		set
		{
			_leftItem = (ISFCElement)((value is ISFCElement) ? value : null);
		}
	}

	public object RightItem
	{
		get
		{
			return _rightItem;
		}
		set
		{
			_rightItem = (ISFCElement)((value is ISFCElement) ? value : null);
		}
	}

	public DiffState DiffState => _diffState;

	public SFCDiffItem(ISFCElement leftItem, ISFCElement rightItem, DiffState diffState)
	{
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		_leftItem = leftItem;
		_rightItem = rightItem;
		_diffState = diffState;
	}
}
