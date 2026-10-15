using System;
using System.Drawing;

namespace _3S.CoDeSys.CFCEditor;

public class CFCItemsMovedEventArgs : EventArgs
{
	private Guid _guidSourceObj = Guid.Empty;

	private Guid _guidDestObj = Guid.Empty;

	private long[] _itemIds;

	private Point _offset;

	public Guid GuidSourceObj => _guidSourceObj;

	public Guid GuidDestObj => _guidDestObj;

	public long[] ItemIds => _itemIds;

	public Point Offset => _offset;

	public CFCItemsMovedEventArgs(long[] itemIds, Point offset)
	{
		_itemIds = itemIds;
		_offset = offset;
	}

	public CFCItemsMovedEventArgs(Guid guidSourceObj, Guid guidDestObj, long[] itemIds, Point offset)
	{
		_guidSourceObj = guidSourceObj;
		_guidDestObj = guidDestObj;
		_itemIds = itemIds;
		_offset = offset;
	}
}
