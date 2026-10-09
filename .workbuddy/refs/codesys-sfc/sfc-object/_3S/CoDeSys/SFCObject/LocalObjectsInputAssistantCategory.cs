using System;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

public class LocalObjectsInputAssistantCategory : IInputAssistantCategory2, IInputAssistantCategory
{
	public delegate bool ValidObjectDelegate(int nProjectHandle, Guid objectGuid);

	private string _stName;

	private ValidObjectDelegate _filter;

	public string Name
	{
		get
		{
			return _stName;
		}
		set
		{
			_stName = value;
		}
	}

	public bool EnableWithArguments => false;

	public bool Sorted => false;

	public bool EnableStructuredView => false;

	public LocalObjectsInputAssistantCategory(ValidObjectDelegate filter)
	{
		_stName = Strings.GetString("InputAssistantCategory.Subobjects.Name");
		_filter = filter;
	}

	public bool GetFlag(CategoryFlags cfFlag)
	{
		return false;
	}

	public void SetFlag(CategoryFlags cfFlag, bool bSetTrue)
	{
	}

	public bool IsEmpty(int nProjectHandle, Guid objectGuid)
	{
		IInputAssistantItem[] items = GetItems(bStructuredView: false, nProjectHandle, objectGuid);
		if (items == null || items.Length == 0)
		{
			return true;
		}
		return false;
	}

	public IInputAssistantItem[] GetItems(bool bStructuredView, int nProjectHandle, Guid objectGuid)
	{
		LList<IInputAssistantItem> lList = new LList<IInputAssistantItem>();
		IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(nProjectHandle, objectGuid);
		Guid[] subObjectGuids = metaObjectStub.SubObjectGuids;
		foreach (Guid guid in subObjectGuids)
		{
			if (_filter == null || _filter(nProjectHandle, guid))
			{
				IMetaObjectStub metaObjectStub2 = APEnvironment.ObjectMgr.GetMetaObjectStub(nProjectHandle, guid);
				lList.Add((IInputAssistantItem)(object)new SimpleInputAssistantItem(metaObjectStub2.Name, ((IEngine)APEnvironment.Engine).Frame.GetIconForObject(metaObjectStub2, false)));
			}
		}
		if (typeof(IActionObject).IsAssignableFrom(metaObjectStub.ObjectType))
		{
			Guid parentObjectGuid = metaObjectStub.ParentObjectGuid;
			subObjectGuids = APEnvironment.ObjectMgr.GetMetaObjectStub(nProjectHandle, parentObjectGuid).SubObjectGuids;
			foreach (Guid guid2 in subObjectGuids)
			{
				if (!(guid2 == objectGuid) && (_filter == null || _filter(nProjectHandle, guid2)))
				{
					IMetaObjectStub metaObjectStub3 = APEnvironment.ObjectMgr.GetMetaObjectStub(nProjectHandle, guid2);
					lList.Add((IInputAssistantItem)(object)new SimpleInputAssistantItem(metaObjectStub3.Name, ((IEngine)APEnvironment.Engine).Frame.GetIconForObject(metaObjectStub3, false)));
				}
			}
		}
		IInputAssistantItem[] result = null;
		if (lList.Count > 0)
		{
			result = lList.ToArray();
		}
		return result;
	}
}
