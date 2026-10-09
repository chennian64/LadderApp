using System;
using System.Drawing;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.ImplementationObject;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{BA020298-5C00-4558-8DA5-551CFF5B4AA9}")]
public class SFCImplementationObjectFactory : IImplementationObjectFactory, IRequiresState
{
	public Icon LargeIcon => SmallIcon;

	public string Description => Name;

	public string Name => Strings.GetString("Factory.Name");

	public Icon SmallIcon => Strings.GetIcon("SFCSmall.ico");

	public IImplementationObject Create()
	{
		SFCImplementationObject sFCImplementationObject = new SFCImplementationObject();
		((ISFCImplementationObject)sFCImplementationObject).AddCategoriesAndAttributes();
		SFCElementFactory sFCElementFactory = new SFCElementFactory();
		ISFCStep val = sFCElementFactory.CreateStep();
		((ISFCElement)val).Name.Value.Value = "Init";
		val.InitStep = true;
		ISFCTransition val2 = sFCElementFactory.CreateTransition();
		((ISFCElement)val2).Name.Value.Value = "TRUE";
		ISFCJump val3 = sFCElementFactory.CreateJump();
		((ISFCElement)val3).Name.Value.Value = "Init";
		((ISFCImplementationObject)sFCImplementationObject).Root.AppendElement((ISFCSegmentElement)(object)val);
		((ISFCImplementationObject)sFCImplementationObject).Root.AppendElement((ISFCSegmentElement)(object)val2);
		((ISFCImplementationObject)sFCImplementationObject).Root.AppendElement((ISFCSegmentElement)(object)val3);
		return (IImplementationObject)(object)sFCImplementationObject;
	}

	public static Guid TypeGuid(Type type)
	{
		if (type.GetCustomAttributes(typeof(TypeGuidAttribute), inherit: false) is TypeGuidAttribute[] array && array.Length != 0)
		{
			return array[0].Guid;
		}
		return Guid.Empty;
	}
}
