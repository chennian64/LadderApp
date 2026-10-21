using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationObjects.AlarmClass.Wizard;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{F479A5CE-C1B3-42c5-8B3A-2248ABFBED0E}")]
internal class AlarmClassObjectFactory : AlarmConfigurationChildObjectFactory, IObjectFactory
{
	private AlarmClassWizardPage _wizard;

	public override Control WizardPage
	{
		get
		{
			_wizard = new AlarmClassWizardPage();
			return _wizard;
		}
	}

	public override Control ObjectNameControl => _wizard.ObjectNameControl;

	public Guid Namespace => Guids.ALARM_CLASS_NAMESPACE;

	public string Name => Strings.AlarmClassObjectName;

	public string Description => Strings.AlarmClassObjectDescription;

	public override Icon SmallIcon => APEnvironment.Engine.ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.AlarmConfigurationObjects.Resources.AlarmClassSmall.ico");

	public string ObjectBaseName => "AlarmClass";

	public Type ObjectType => typeof(AlarmClassObject);

	public override IObject Create()
	{
		if (_wizard.AlarmClassTemplate == null)
		{
			return (IObject)(object)new AlarmClassObject();
		}
		return (IObject)(object)_wizard.AlarmClassTemplate.CreateAlarmClass();
	}
}
