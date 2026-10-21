using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{9648A4D4-B4EA-4911-BF8B-CB330FFEE21B}")]
public sealed class AlarmConfigurationObjectFactory : IObjectFactory
{
	private AlarmConfigurationWizardPage _wizard = new AlarmConfigurationWizardPage();

	public Guid Namespace => Guid.Empty;

	public string Name => Strings.AlarmConfigurationObjectName;

	public string Description => Strings.AlarmConfigurationObjectDescription;

	public Icon SmallIcon => APEnvironment.Engine.ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.AlarmConfigurationObjects.Resources.AlarmConfigurationSmall.ico");

	public Icon LargeIcon => SmallIcon;

	public Control WizardPage => _wizard;

	public Control ObjectNameControl => _wizard.ObjectNameControl;

	public string ObjectBaseName => "Alarm Configuration";

	public Type ObjectType => typeof(AlarmConfigurationObject);

	public Type[] EmbeddedObjectTypes => null;

	public IObject Create()
	{
		return (IObject)(object)new AlarmConfigurationObject();
	}

	public void ObjectCreated(int nProjectHandle, Guid guidObject)
	{
	}

	public IObject Create(string[] stBatchArguments)
	{
		return Create();
	}

	public bool AcceptsParentObject(IObject parentObject)
	{
		return AlarmConfigurationCommon.AcceptsParentObject(parentObject);
	}
}
