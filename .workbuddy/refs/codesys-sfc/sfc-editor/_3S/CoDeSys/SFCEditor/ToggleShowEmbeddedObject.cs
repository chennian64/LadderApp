#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.NavigatorControl;
using _3S.CoDeSys.POUObject;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{DCD1EE27-6F0F-482F-B8A3-CF4D7D051887}")]
public class ToggleShowEmbeddedObject : BaseSFCCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "sfc", "toggleshowembeddedobjects" };

	public string Description => Strings.GetString("Command.ToggleShowHideEmbeddedObject.Description");

	public override string Name
	{
		get
		{
			if (OptionsHelper.ShowEmbeddedObjects)
			{
				return Strings.GetString("Command.ToggleHideEmbeddedObject.Name");
			}
			return Strings.GetString("Command.ToggleShowEmbeddedObject.Name");
		}
	}

	public override bool Enabled => true;

	public string[] BatchCommand => BATCH_COMMAND;

	public override bool IsVisible(bool bContextMenu)
	{
		if (bContextMenu)
		{
			IProject primaryProject = APEnvironment.Engine.Projects.PrimaryProject;
			if (primaryProject != null && primaryProject.SelectedSVNodes != null && primaryProject.SelectedSVNodes.Length == 1)
			{
				ISVNode val = primaryProject.SelectedSVNodes[0];
				IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(val.ProjectHandle, val.ObjectGuid);
				Debug.Assert(metaObjectStub != null);
				if (typeof(IPOUObject).IsAssignableFrom(metaObjectStub.ObjectType))
				{
					if (metaObjectStub.EmbeddedObjectTypes != null && metaObjectStub.EmbeddedObjectTypes.Length == 2 && typeof(ISFCImplementationObject).IsAssignableFrom(metaObjectStub.EmbeddedObjectTypes[1]))
					{
						return true;
					}
				}
				else if (typeof(IActionObject).IsAssignableFrom(metaObjectStub.ObjectType) && metaObjectStub.EmbeddedObjectTypes != null && metaObjectStub.EmbeddedObjectTypes.Length == 1 && typeof(ISFCImplementationObject).IsAssignableFrom(metaObjectStub.EmbeddedObjectTypes[0]))
				{
					return true;
				}
			}
		}
		return false;
	}

	public void ExecuteBatch(string[] arguments)
	{
		OptionsHelper.ShowEmbeddedObjects = !OptionsHelper.ShowEmbeddedObjects;
		if (APEnvironment.Engine.Frame == null)
		{
			return;
		}
		IView[] views = APEnvironment.Engine.Frame.GetViews();
		if (views == null)
		{
			return;
		}
		IView[] array = views;
		foreach (IView val in array)
		{
			if (val is INavigatorControl)
			{
				((INavigatorControl)((val is INavigatorControl) ? val : null)).Refill();
			}
		}
	}
}
