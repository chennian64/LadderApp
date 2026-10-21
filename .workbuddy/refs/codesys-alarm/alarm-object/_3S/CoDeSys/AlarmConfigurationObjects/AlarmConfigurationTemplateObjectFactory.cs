using System;
using System.Collections.Generic;
using System.Windows.Forms;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.LibManObject;
using _3S.CoDeSys.ObjectManagerUtilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

internal abstract class AlarmConfigurationTemplateObjectFactory : AlarmConfigurationChildObjectFactory
{
	public override Control WizardPage
	{
		get
		{
			//IL_0066: Unknown result type (might be due to invalid IL or missing references)
			//IL_006c: Expected O, but got Unknown
			int handle = APEnvironment.Engine.Projects.PrimaryProject.Handle;
			List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(handle, typeof(ILibManObject), Guid.Empty);
			ILibManObject val = null;
			if (allObjects != null)
			{
				foreach (IObject item in allObjects)
				{
					if (item.MetaObject.ParentObjectGuid.Equals(Guid.Empty))
					{
						val = (ILibManObject)item;
						break;
					}
				}
			}
			bool flag = false;
			if (val != null)
			{
				int count = val.Count;
				int num = 0;
				while (num < count && !flag)
				{
					ILibManItem val2 = val[num];
					if ("#AC_ModuleBase".Equals(val2.Name))
					{
						flag = true;
					}
					else
					{
						num++;
					}
				}
			}
			if (flag)
			{
				return base.WizardPage;
			}
			return null;
		}
	}
}
