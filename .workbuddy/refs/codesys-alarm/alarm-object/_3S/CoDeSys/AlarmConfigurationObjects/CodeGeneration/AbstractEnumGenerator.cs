using _3S.CoDeSys.ApplicationObject;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.DeviceObject;
using _3S.CoDeSys.ObjectManagerUtilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal abstract class AbstractEnumGenerator
{
	private IObject _obj;

	private string _stPrefix;

	protected bool CodegenerationForDataSource => !string.IsNullOrEmpty(_stPrefix);

	protected string FullyQualifiedApplicationName
	{
		get
		{
			IMetaObjectStub val = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindOwningObject(_obj.MetaObject.ProjectHandle, _obj.MetaObject.ObjectGuid, typeof(IDeviceObject));
			IMetaObjectStub val2 = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).FindOwningObject(_obj.MetaObject.ProjectHandle, _obj.MetaObject.ObjectGuid, typeof(IApplicationObject));
			return $"{val.Name}_{val2.Name}";
		}
	}

	internal AbstractEnumGenerator(IObject obj, string stPrefix)
	{
		_stPrefix = stPrefix;
		_obj = obj;
	}

	protected string GetEnumIdentifyingAttribute(string stImplementingClassGuid)
	{
		string result = string.Empty;
		if (CompilerVersions.GE_V35_3)
		{
			result = string.Format("{{attribute '{0}' := '{1}'}}", "generated_intellisense_item", stImplementingClassGuid);
		}
		return result;
	}
}
