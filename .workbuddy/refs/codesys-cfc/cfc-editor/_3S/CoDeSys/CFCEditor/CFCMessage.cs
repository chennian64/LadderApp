using System;
using System.Runtime.CompilerServices;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCMessage : MessageStorageMessage, IMessage
{
	private static int ProjectHandleIntern
	{
		get
		{
			if (((IEngine)APEnvironment.Engine).Projects != null && ((IEngine)APEnvironment.Engine).Projects.PrimaryProject != null)
			{
				return ((IEngine)APEnvironment.Engine).Projects.PrimaryProject.Handle;
			}
			return -1;
		}
	}

	public Severity Severity => (Severity)base.SeverityInt;

	public CFCMessage(string stText)
		: base(ProjectHandleIntern, Guid.Empty, stText, 16, 0, 0L, 0)
	{
	}

	public CFCMessage(Severity sev, string stText)
		: base(ProjectHandleIntern, Guid.Empty, stText, (int)sev, 0, 0L, 0)
	{
	}//IL_000c: Unknown result type (might be due to invalid IL or missing references)
	//IL_0016: Expected I4, but got Unknown


	public CFCMessage(Severity sev, string stText, Guid objGuid)
		: base(ProjectHandleIntern, objGuid, stText, (int)sev, 0, 0L, 0)
	{
	}//IL_0008: Unknown result type (might be due to invalid IL or missing references)
	//IL_0012: Expected I4, but got Unknown


	public CFCMessage(Severity sev, string stText, Guid objGuid, int nProjectHandle)
		: base(nProjectHandle, objGuid, stText, (int)sev, 0, 0L, 0)
	{
	}//IL_0005: Unknown result type (might be due to invalid IL or missing references)
	//IL_000f: Expected I4, but got Unknown


	public CFCMessage(Severity sev, string stText, Guid objGuid, int nProjectHandle, long lPosition)
		: base(nProjectHandle, objGuid, stText, (int)sev, 0, lPosition, 0)
	{
	}//IL_0005: Unknown result type (might be due to invalid IL or missing references)
	//IL_000f: Expected I4, but got Unknown


	[SpecialName]
	int IMessage.get_ProjectHandle()
	{
		return base.ProjectHandle;
	}

	[SpecialName]
	Guid IMessage.get_ObjectGuid()
	{
		return base.ObjectGuid;
	}

	[SpecialName]
	long IMessage.get_Position()
	{
		return base.Position;
	}

	[SpecialName]
	short IMessage.get_PositionOffset()
	{
		return base.PositionOffset;
	}

	[SpecialName]
	short IMessage.get_Length()
	{
		return base.Length;
	}

	[SpecialName]
	string IMessage.get_Text()
	{
		return base.Text;
	}
}
