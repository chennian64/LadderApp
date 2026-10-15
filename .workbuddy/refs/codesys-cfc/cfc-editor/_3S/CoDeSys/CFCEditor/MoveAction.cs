#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.CFCObject;

namespace _3S.CoDeSys.CFCEditor;

internal class MoveAction : AbstractAction
{
	private long[] _itemIds;

	private Point _offset;

	private ICFCConnectionPathTable _table;

	public override string Description => string.Empty;

	public MoveAction(IHost host, long[] itemIds, Point offset)
		: base(host)
	{
		if (itemIds == null)
		{
			throw new ArgumentNullException("itemIds");
		}
		_itemIds = itemIds;
		_offset = offset;
	}

	public override object Undo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		long[] itemIds = _itemIds;
		foreach (long num in itemIds)
		{
			ICFCItem val = modifiableImplementationObject.Find(num);
			Debug.Assert(val != null);
			val.Bounds = new Rectangle(val.Bounds.X - _offset.X, val.Bounds.Y - _offset.Y, val.Bounds.Width, val.Bounds.Height);
		}
		if (_table != null)
		{
			_host.RoutingImplementationObject.RoutingPaths = _table;
		}
		return _itemIds;
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		long[] itemIds = _itemIds;
		foreach (long num in itemIds)
		{
			ICFCItem val = modifiableImplementationObject.Find(num);
			Debug.Assert(val != null);
			val.Bounds = new Rectangle(val.Bounds.X + _offset.X, val.Bounds.Y + _offset.Y, val.Bounds.Width, val.Bounds.Height);
		}
		ref ICFCConnectionPathTable table = ref _table;
		object obj = ((ICloneable)_host.RoutingImplementationObject.RoutingPaths).Clone();
		table = (ICFCConnectionPathTable)((obj is ICFCConnectionPathTable) ? obj : null);
		return _itemIds;
	}
}
