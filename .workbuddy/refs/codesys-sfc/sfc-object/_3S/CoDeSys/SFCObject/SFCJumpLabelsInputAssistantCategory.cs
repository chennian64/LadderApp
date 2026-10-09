using System;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{7D940416-942F-460e-AABC-086AC7347B38}")]
public class SFCJumpLabelsInputAssistantCategory : IInputAssistantCategory
{
	private string _stName;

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

	public bool EnableStructuredView => false;

	public SFCJumpLabelsInputAssistantCategory()
	{
		_stName = Strings.GetString("InputAssistantCategory.Labels.Name");
	}

	public IInputAssistantItem[] GetItems(bool bStructuredView, int nProjectHandle, Guid objectGuid)
	{
		Type[] embeddedObjectTypes = APEnvironment.ObjectMgr.GetMetaObjectStub(nProjectHandle, objectGuid).EmbeddedObjectTypes;
		for (int i = 0; i < embeddedObjectTypes.Length; i++)
		{
			if (typeof(ISFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[i]))
			{
				IEmbeddedObject obj = APEnvironment.ObjectMgr.GetObjectToRead(nProjectHandle, objectGuid).Object.EmbeddedObjects[i];
				IEmbeddedObject obj2 = ((obj is ISFCImplementationObject) ? obj : null);
				SFCLabelItemCollector sFCLabelItemCollector = new SFCLabelItemCollector();
				((ISFCElement)((ISFCImplementationObject)obj2).Root).Accept((ISFCElementVisitor)(object)sFCLabelItemCollector);
				return sFCLabelItemCollector.Items;
			}
		}
		return null;
	}
}
