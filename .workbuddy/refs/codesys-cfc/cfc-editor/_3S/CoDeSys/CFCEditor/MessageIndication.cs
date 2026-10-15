using System;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

public class MessageIndication
{
	private static readonly Predicate<IMessage> _declineMessagePredicate = (IMessage p) => (int)p.Severity != 1 && (int)p.Severity != 2 && (int)p.Severity != 4;

	public long ItemId { get; private set; }

	public string Text { get; private set; }

	public Severity Severity { get; private set; }

	public bool Precompile { get; private set; }

	public Guid ObjectGuid { get; private set; }

	public IMessage Message { get; private set; }

	private MessageIndication()
	{
	}

	public static MessageIndication Create(IMessage message, IMessageCategory category, CFCEditor editor)
	{
		//IL_018f: Unknown result type (might be due to invalid IL or missing references)
		if (message.ProjectHandle != editor.ProjectHandle && message.ProjectHandle != -1)
		{
			return null;
		}
		if (message.ObjectGuid != editor.ObjectGuid)
		{
			return null;
		}
		Guid guid = TypeGuidAttribute.FromObject((object)category).Guid;
		bool precompile;
		if (guid == MessageIndicationController.GUID_COMPILEMESSAGECATEGORY)
		{
			precompile = false;
			if (_declineMessagePredicate(message))
			{
				return null;
			}
		}
		else
		{
			if (!(guid == MessageIndicationController.GUID_PRECOMPILEMESSAGECATEGORY))
			{
				return null;
			}
			precompile = true;
			if (_declineMessagePredicate(message))
			{
				return null;
			}
		}
		ICFCImplementationObject implementationObject = editor.ImplementationObject;
		if (implementationObject == null)
		{
			return null;
		}
		PositionHelper.SplitPosition(message.Position, out var nPositionId, out var _);
		ICFCItem val = implementationObject.Find(nPositionId);
		if (val == null)
		{
			return null;
		}
		ICFCElement val2 = (ICFCElement)((val.OwningList != null && val.OwningList.Owner != null && val.OwningList.Owner is ICFCElement) ? /*isinst with value type is only supported in some contexts*/: null);
		MessageIndication messageIndication = new MessageIndication();
		messageIndication.ItemId = ((val2 != null) ? ((ICFCItem)val2).Id : val.Id);
		messageIndication.Text = message.Text.Replace("\r\n", " ").Replace("\r", " ").Replace("\n", " ")
			.Replace("\t", " ")
			.Replace("  ", " ");
		if (messageIndication.Text.Length > 80)
		{
			messageIndication.Text = messageIndication.Text.Substring(0, 80) + " [...]";
		}
		messageIndication.Severity = message.Severity;
		messageIndication.Precompile = precompile;
		messageIndication.ObjectGuid = message.ObjectGuid;
		messageIndication.Message = message;
		return messageIndication;
	}
}
