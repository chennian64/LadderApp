using System;

namespace Inovance.InoPro.InoControls;

public abstract class GenericCellTreeTableViewCellData : IComparable
{
	public abstract GenericCellDataType Type { get; }

	public abstract int CompareTo(object obj);
}
