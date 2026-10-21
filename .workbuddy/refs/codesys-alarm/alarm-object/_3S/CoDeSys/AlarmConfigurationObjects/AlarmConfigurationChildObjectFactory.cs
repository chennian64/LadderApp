using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

internal abstract class AlarmConfigurationChildObjectFactory
{
	private AlarmConfigurationChildWizardPage _wizard = new AlarmConfigurationChildWizardPage();

	public virtual Control WizardPage => _wizard;

	public virtual Control ObjectNameControl => _wizard.ObjectNameControl;

	public abstract Icon SmallIcon { get; }

	public Icon LargeIcon => SmallIcon;

	public Type[] EmbeddedObjectTypes => null;

	public virtual void ObjectCreated(int nProjectHandle, Guid guidObject)
	{
	}

	public abstract IObject Create();

	public IObject Create(string[] stBatchArguments)
	{
		return Create();
	}

	public virtual bool AcceptsParentObject(IObject parentObject)
	{
		return AlarmCommon.AcceptsParentObject(parentObject);
	}
}
