using System;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.CFCObject;

internal class ConnectionMarksInputAssistantCategory : IInputAssistantCategory
{
	public bool EnableStructuredView => false;

	public string Name { get; set; }

	public ConnectionMarksInputAssistantCategory()
	{
		Name = Strings.ConnectionMarkInputAssistantCategory_Name;
	}

	public IInputAssistantItem[] GetItems(bool bStructuredView, int nProjectHandle, Guid objectGuid)
	{
		CollectItemsVisitor collectItemsVisitor = new CollectItemsVisitor((ICFCItem p) => p is CFCSourceConnectionMark || p is CFCSinkConnectionMark);
		List<IInputAssistantItem> list = new List<IInputAssistantItem>();
		if (((IObjectManager)APEnvironment.ObjectMgr).ExistsObject(nProjectHandle, objectGuid))
		{
			try
			{
				IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(nProjectHandle, objectGuid);
				PropertyInfo property = ((object)objectToRead.Object).GetType().GetProperty("Implementation");
				ICFCImplementationObject val = null;
				if (property != null)
				{
					object value = property.GetValue(objectToRead.Object, null);
					val = (ICFCImplementationObject)((value is ICFCImplementationObject) ? value : null);
					if (val != null)
					{
						val.Accept((ICFCItemVisitor)(object)collectItemsVisitor);
						foreach (ICFCItem item in collectItemsVisitor.Result)
						{
							string stName = string.Empty;
							if (item is CFCSourceConnectionMark)
							{
								stName = (item as CFCSourceConnectionMark).Name;
							}
							if (!string.IsNullOrEmpty(stName) && !list.Any((IInputAssistantItem p) => p.Name.Equals(stName, StringComparison.InvariantCultureIgnoreCase)))
							{
								list.Add((IInputAssistantItem)(object)new ConnectionMarkInputAssistantItem(stName));
							}
						}
					}
				}
			}
			catch
			{
			}
		}
		return list.ToArray();
	}
}
