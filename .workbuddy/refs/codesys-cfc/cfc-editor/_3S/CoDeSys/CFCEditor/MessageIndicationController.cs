using System;
using System.Collections.Generic;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.CFCEditor;

public class MessageIndicationController
{
	private bool _requiresUpdateLanguageModel;

	private bool _updateLanguageModelTakesTooLong;

	private static Timer s_timer;

	public static readonly Guid GUID_COMPILEMESSAGECATEGORY;

	public static readonly Guid GUID_PRECOMPILEMESSAGECATEGORY;

	public CFCEditor CFCEditor { get; private set; }

	public List<MessageIndication> MessageIndications { get; private set; }

	public bool DuringUpdateLanguageModel { get; private set; }

	private bool Enabled => SmartCodingOptionsHelper.EnablePreCompileCheck;

	public event MessagesModifiedEventHandler MessagesModified;

	static MessageIndicationController()
	{
		s_timer = new Timer();
		GUID_COMPILEMESSAGECATEGORY = new Guid("{97F48D64-A2A3-4856-B640-75C046E37EA9}");
		GUID_PRECOMPILEMESSAGECATEGORY = new Guid("{217bc73e-759b-4a3c-bfa1-991c938a6541}");
		s_timer.Interval = 1000;
		s_timer.Start();
	}

	protected virtual void OnMessagesModified(EventArgs e)
	{
		if (this.MessagesModified != null)
		{
			this.MessagesModified(this, e);
		}
	}

	public MessageIndicationController(CFCEditor cfceditor)
	{
		if (cfceditor == null)
		{
			throw new ArgumentNullException("cfceditor");
		}
		CFCEditor = cfceditor;
		MessageIndications = new List<MessageIndication>();
	}

	public void Initialize()
	{
		//IL_0056: Unknown result type (might be due to invalid IL or missing references)
		//IL_0060: Expected O, but got Unknown
		//IL_006c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0076: Expected O, but got Unknown
		//IL_0102: Unknown result type (might be due to invalid IL or missing references)
		//IL_010c: Expected O, but got Unknown
		IMessageCategory[] categories = ((IMessageStorage)APEnvironment.MessageStorage).Categories;
		foreach (IMessageCategory val in categories)
		{
			IMessage[] messages = ((IMessageStorage)APEnvironment.MessageStorage).GetMessages(val);
			foreach (IMessage message in messages)
			{
				OnMessageAdded(val, message);
			}
		}
		((IMessageStorage)APEnvironment.MessageStorage).MessageAdded += new MessageEventHandler(OnMessageAdded);
		((IMessageStorage)APEnvironment.MessageStorage).MessagesCleared += new MessageCategoryEventHandler(OnMessagesCleared);
		APEnvironment.MessageStorage.MessagesRemoved += OnMessagesRemoved;
		CFCEditor.GfxEdControl.CellAdded += OnGfxEdControlCellAdded;
		CFCEditor.GfxEdControl.CellRemoved += OnGfxEdControlCellRemoved;
		CFCEditor.GfxEdControl.CellChanged += OnGfxEdControlCellAdded;
		s_timer.Tick += OnTimerTick;
		((IObjectManager)APEnvironment.ObjectMgr).ObjectModified += new ObjectModifiedEventHandler(OnObjectMgrObjectModified);
	}

	private void OnObjectMgrObjectModified(object sender, ObjectModifiedEventArgs e)
	{
		if (e.ObjectGuid == CFCEditor.ObjectGuid && e.ProjectHandle == CFCEditor.ProjectHandle)
		{
			MessageIndications.RemoveAll((MessageIndication p) => !p.Precompile);
		}
	}

	private void OnGfxEdControlCellRemoved(object sender, GfxCellEventArgs e)
	{
		_requiresUpdateLanguageModel = true;
	}

	private void OnGfxEdControlCellAdded(object sender, GfxCellEventArgs e)
	{
		_requiresUpdateLanguageModel = true;
	}

	public void Uninitialize()
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Expected O, but got Unknown
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Expected O, but got Unknown
		//IL_00bf: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c9: Expected O, but got Unknown
		((IMessageStorage)APEnvironment.MessageStorage).MessageAdded -= new MessageEventHandler(OnMessageAdded);
		((IMessageStorage)APEnvironment.MessageStorage).MessagesCleared -= new MessageCategoryEventHandler(OnMessagesCleared);
		APEnvironment.MessageStorage.MessagesRemoved -= OnMessagesRemoved;
		CFCEditor.GfxEdControl.CellAdded -= OnGfxEdControlCellAdded;
		CFCEditor.GfxEdControl.CellRemoved -= OnGfxEdControlCellRemoved;
		CFCEditor.GfxEdControl.CellChanged -= OnGfxEdControlCellAdded;
		if (s_timer != null)
		{
			s_timer.Tick -= OnTimerTick;
		}
		((IObjectManager)APEnvironment.ObjectMgr).ObjectModified += new ObjectModifiedEventHandler(OnObjectMgrObjectModified);
	}

	private void InvalidateEditorControl()
	{
		CFCEditor.GfxEdControl.Invalidate();
	}

	public IEnumerable<MessageIndication> GetMessageIndications(Predicate<MessageIndication> predicate)
	{
		if (!CFCEditor.Offline || !Enabled || CFCEditor.ImplementationObject == null)
		{
			yield break;
		}
		foreach (MessageIndication messageIndication in MessageIndications)
		{
			if (messageIndication.ItemId >= 0 && predicate(messageIndication))
			{
				yield return messageIndication;
			}
		}
	}

	public MessageIndication GetMessageIndication(long nItemId)
	{
		if (!CFCEditor.Offline || !Enabled)
		{
			return null;
		}
		foreach (MessageIndication messageIndication in MessageIndications)
		{
			if (messageIndication.ItemId == nItemId)
			{
				return messageIndication;
			}
		}
		return null;
	}

	private void OnMessageAdded(IMessageCategory category, IMessage message)
	{
		MessageIndication messageIndication = MessageIndication.Create(message, category, CFCEditor);
		if (messageIndication != null)
		{
			MessageIndications.Add(messageIndication);
			OnMessagesModified(EventArgs.Empty);
			InvalidateEditorControl();
		}
	}

	private void OnMessagesRemoved(object sender, MessagesRemovedEventArgs args)
	{
		Guid guid = TypeGuidAttribute.FromObject((object)args.Category).Guid;
		if (guid == GUID_PRECOMPILEMESSAGECATEGORY)
		{
			MessageIndications.RemoveAll((MessageIndication p) => p.Precompile && args.Match(p.Message));
			OnMessagesModified(EventArgs.Empty);
			InvalidateEditorControl();
		}
		else if (guid == GUID_COMPILEMESSAGECATEGORY)
		{
			MessageIndications.RemoveAll((MessageIndication p) => !p.Precompile && args.Match(p.Message));
			OnMessagesModified(EventArgs.Empty);
			InvalidateEditorControl();
		}
	}

	private void OnMessagesCleared(IMessageCategory category)
	{
		Guid guid = TypeGuidAttribute.FromObject((object)category).Guid;
		if (guid == GUID_PRECOMPILEMESSAGECATEGORY)
		{
			MessageIndications.RemoveAll((MessageIndication p) => p.Precompile);
			OnMessagesModified(EventArgs.Empty);
			InvalidateEditorControl();
		}
		else if (guid == GUID_COMPILEMESSAGECATEGORY)
		{
			MessageIndications.RemoveAll((MessageIndication p) => !p.Precompile);
			OnMessagesModified(EventArgs.Empty);
			InvalidateEditorControl();
		}
	}

	private void OnTimerTick(object sender, EventArgs e)
	{
		if (!_requiresUpdateLanguageModel)
		{
			return;
		}
		_requiresUpdateLanguageModel = false;
		if (!_updateLanguageModelTakesTooLong)
		{
			DuringUpdateLanguageModel = true;
			long ticks = DateTime.Now.Ticks;
			IEditor[] editors = ((IEngine)APEnvironment.Engine).EditorManager.GetEditors(CFCEditor.ProjectHandle, CFCEditor.ObjectGuid);
			foreach (IEditor val in editors)
			{
				((IEngine)APEnvironment.Engine).EditorManager.SaveEditor(val, true);
			}
			long ticks2 = DateTime.Now.Ticks;
			DuringUpdateLanguageModel = false;
			if (ticks2 - ticks > 1000000)
			{
				_updateLanguageModelTakesTooLong = true;
			}
		}
	}

	internal MessageIndication GetPageMessage(ICFCPage page)
	{
		if (!CFCEditor.Offline || !Enabled)
		{
			return null;
		}
		MessageIndication messageIndication = null;
		MessageIndication messageIndication2 = null;
		MessageIndication messageIndication3 = null;
		MessageIndication messageIndication4 = null;
		foreach (MessageIndication messageIndication5 in MessageIndications)
		{
			ICFCItem obj = CFCEditor.ImplementationObject.Find(messageIndication5.ItemId);
			ICFCElement2 val = (ICFCElement2)(object)((obj is ICFCElement2) ? obj : null);
			if (val != null && val.OwningPageId == ((ICFCItem)page).Id)
			{
				if (messageIndication == null)
				{
					messageIndication = (IsPrecompileError(messageIndication5) ? messageIndication5 : null);
				}
				if (messageIndication2 == null)
				{
					messageIndication2 = (IsCompileError(messageIndication5) ? messageIndication5 : null);
				}
				if (messageIndication3 == null)
				{
					messageIndication3 = (IsPrecompileWarning(messageIndication5) ? messageIndication5 : null);
				}
				if (messageIndication4 == null)
				{
					messageIndication4 = (IsCompileWarning(messageIndication5) ? messageIndication5 : null);
				}
			}
		}
		if (messageIndication != null)
		{
			return messageIndication;
		}
		if (messageIndication2 != null)
		{
			return messageIndication2;
		}
		if (messageIndication3 != null)
		{
			return messageIndication3;
		}
		if (messageIndication4 != null)
		{
			return messageIndication4;
		}
		return null;
	}

	internal static bool IsCompileWarning(MessageIndication message)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Invalid comparison between Unknown and I4
		if (!message.Precompile)
		{
			return (int)message.Severity == 4;
		}
		return false;
	}

	internal static bool IsPrecompileWarning(MessageIndication message)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Invalid comparison between Unknown and I4
		if (message.Precompile)
		{
			return (int)message.Severity == 4;
		}
		return false;
	}

	internal static bool IsCompileError(MessageIndication message)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Invalid comparison between Unknown and I4
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Invalid comparison between Unknown and I4
		if (!message.Precompile)
		{
			if ((int)message.Severity != 2)
			{
				return (int)message.Severity == 1;
			}
			return true;
		}
		return false;
	}

	internal static bool IsPrecompileError(MessageIndication message)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Invalid comparison between Unknown and I4
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Invalid comparison between Unknown and I4
		if (message.Precompile)
		{
			if ((int)message.Severity != 2)
			{
				return (int)message.Severity == 1;
			}
			return true;
		}
		return false;
	}
}
