#define DEBUG
using System;
using System.Diagnostics;
using System.IO;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.Utilities;
using _3S.CoDeSys.WorkspaceObject;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common;

internal sealed class ProjectOptions
{
	private static readonly Guid GUID_WORKSPACEOBJECT = new Guid("{6470A90F-B7CB-43ac-9AE5-94B2338B4573}");

	private static readonly string SUPPRESS_TEXTLIST_CLEANUP_MESSAGE = "SuppressTextlistCleanupMessage";

	private static readonly string DO_TEXTLIST_CLEANUP = "DoTextlistCleanup";

	private const string SUB_KEY = "{03DC5B20-4217-4AD9-8A72-9DB02305FD06}";

	private static ProjectOptions _instance;

	internal static ProjectOptions Instance
	{
		get
		{
			if (_instance == null)
			{
				_instance = new ProjectOptions();
			}
			return _instance;
		}
	}

	internal bool SuppressTextlistCleanupMessage
	{
		get
		{
			bool result = false;
			if (OptionKey.HasValue(SUPPRESS_TEXTLIST_CLEANUP_MESSAGE, typeof(bool)))
			{
				result = (bool)OptionKey[SUPPRESS_TEXTLIST_CLEANUP_MESSAGE];
			}
			return result;
		}
		set
		{
			OptionKey[SUPPRESS_TEXTLIST_CLEANUP_MESSAGE] = value;
		}
	}

	internal PromptResult DoTextlistCleanup
	{
		get
		{
			int num = 3;
			if (OptionKey.HasValue(DO_TEXTLIST_CLEANUP, typeof(int)))
			{
				num = (int)OptionKey[DO_TEXTLIST_CLEANUP];
			}
			return (PromptResult)num;
		}
		set
		{
			//IL_000a: Unknown result type (might be due to invalid IL or missing references)
			//IL_0010: Expected I4, but got Unknown
			OptionKey[DO_TEXTLIST_CLEANUP] = (int)value;
		}
	}

	private static IOptionKey OptionKey => APEnvironment.OptionStorage.GetRootKey((OptionRoot)2).CreateSubKey("{03DC5B20-4217-4AD9-8A72-9DB02305FD06}");

	private ProjectOptions()
	{
	}

	internal static void SaveOptions()
	{
		IMetaObject val = null;
		try
		{
			int handle = APEnvironment.Engine.Projects.PrimaryProject.Handle;
			val = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(handle, GUID_WORKSPACEOBJECT);
			ChunkedMemoryStream chunkedMemoryStream = new ChunkedMemoryStream();
			APEnvironment.OptionStorage.Save((OptionRoot)0, (Stream)chunkedMemoryStream);
			chunkedMemoryStream.Close();
			IObject @object = val.Object;
			IObject obj = ((@object is IWorkspaceObject) ? @object : null);
			Debug.Assert(obj != null);
			((IWorkspaceObject)obj).OptionData = chunkedMemoryStream.ToArray();
			((IObjectManager)APEnvironment.ObjectMgr).SetObject(val, true, (object)null);
		}
		catch
		{
			if (val != null && val.IsToModify)
			{
				((IObjectManager)APEnvironment.ObjectMgr).SetObject(val, false, (object)null);
			}
		}
	}
}
