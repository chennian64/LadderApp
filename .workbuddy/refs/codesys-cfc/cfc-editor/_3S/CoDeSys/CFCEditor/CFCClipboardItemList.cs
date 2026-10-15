using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{CADE3536-8C81-44b8-95A4-3E4F4059DFE2}")]
[StorageVersion("3.3.0.0")]
public class CFCClipboardItemList : GenericObject2
{
	[DefaultSerialization("Items")]
	[StorageVersion("3.3.0.0")]
	[StorageSaveAsNonGenericCollection("3.3.0.0-3.5.0.255")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private LList<ICFCItem> _items = new LList<ICFCItem>();

	public ICFCItem[] Items => _items.ToArray();

	public CFCClipboardItemList()
	{
	}

	public CFCClipboardItemList(ICFCItem[] items)
	{
		_items.AddRange(items);
	}
}
