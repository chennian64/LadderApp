namespace Inovance.InoPro.InoControls;

public class DefaultPropertyComparer : IPropertyComparer
{
	private bool _bSortAscending = true;

	private bool _bSortByType = true;

	public bool SortAscending
	{
		get
		{
			return _bSortAscending;
		}
		set
		{
			_bSortAscending = value;
		}
	}

	public bool SortByType
	{
		get
		{
			return _bSortByType;
		}
		set
		{
			_bSortByType = value;
		}
	}

	public int Compare(IPropertyNode node0, IPropertyNode node1)
	{
		int num = 0;
		if (_bSortByType)
		{
			if (!(node0 is IPropertyNode3) || !(node1 is IPropertyNode3))
			{
				return -1;
			}
			int sortFlag = ((IPropertyNode3)node0).SortFlag;
			int sortFlag2 = ((IPropertyNode3)node1).SortFlag;
			num = ((sortFlag > sortFlag2) ? 1 : ((sortFlag != sortFlag2) ? (-1) : 0));
		}
		else
		{
			IPropertyItem propertyItem = node1.PropertyItem;
			num = string.Compare(node0.PropertyItem.Name, propertyItem.Name, ignoreCase: true);
		}
		if (!_bSortAscending)
		{
			return -num;
		}
		return num;
	}
}
