using System;
using System.Collections.Generic;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.SFCEditor;

public class MessageIndicationController
{
	private bool _requiresUpdateLanguageModel;

	private bool _updateLanguageModelTakesTooLong;

	private static Timer s_timer;

	public static readonly Guid GUID_COMPILEMESSAGECATEGORY;

	public static readonly Guid GUID_PRECOMPILEMESSAGECATEGORY;

	public SFCEditor SFCEditor { get; private set; }

	public List<MessageIndication> MessageIndications { get; private set; }

	public bool DuringUpdateLanguageModel { get; private set; }

	private bool Enabled => SmartCodingOptionsHelper.EnablePreCompileCheck;

	static MessageIndicationController()
	{
		s_timer = new Timer();
		GUID_COMPILEMESSAGECATEGORY = new Guid("{97F48D64-A2A3-4856-B640-75C046E37EA9}");
		GUID_PRECOMPILEMESSAGECATEGORY = new Guid("{217bc73e-759b-4a3c-bfa1-991c938a6541}");
		s_timer.Interval = 1000;
		s_timer.Start();
	}

	public MessageIndicationController(SFCEditor sfceditor)
	{
		if (sfceditor == null)
		{
			throw new ArgumentNullException("sfceditor");
		}
		SFCEditor = sfceditor;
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
		SFCEditor.GfxEdControl.CellAdded += OnGfxEdControlCellAdded;
		SFCEditor.GfxEdControl.CellRemoved += OnGfxEdControlCellRemoved;
		SFCEditor.GfxEdControl.CellChanged += OnGfxEdControlCellAdded;
		s_timer.Tick += OnTimerTick;
		APEnvironment.ObjectMgr.ObjectModified += new ObjectModifiedEventHandler(OnObjectMgrObjectModified);
	}

	private void OnObjectMgrObjectModified(object sender, ObjectModifiedEventArgs e)
	{
		if (e.ObjectGuid == SFCEditor.ObjectGuid && e.ProjectHandle == SFCEditor.ProjectHandle)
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
		SFCEditor.GfxEdControl.CellAdded -= OnGfxEdControlCellAdded;
		SFCEditor.GfxEdControl.CellRemoved -= OnGfxEdControlCellRemoved;
		SFCEditor.GfxEdControl.CellChanged -= OnGfxEdControlCellAdded;
		if (s_timer != null)
		{
			s_timer.Tick -= OnTimerTick;
		}
		APEnvironment.MessageStorage.MessagesRemoved -= OnMessagesRemoved;
		APEnvironment.ObjectMgr.ObjectModified -= new ObjectModifiedEventHandler(OnObjectMgrObjectModified);
	}

	private void InvalidateEditorControl()
	{
		SFCEditor.GfxEdControl.Invalidate();
	}

	public IEnumerable<MessageIndication> GetMessageIndications(Predicate<MessageIndication> predicate)
	{
		if (SFCEditor.IsOnline() || !Enabled || SFCEditor.GetImplementationObject(bToModify: false) == null)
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
		if (SFCEditor.IsOnline() || !Enabled)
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
		MessageIndication messageIndication = MessageIndication.Create(message, category, SFCEditor);
		if (messageIndication != null)
		{
			MessageIndications.Add(messageIndication);
			InvalidateEditorControl();
		}
	}

	private void OnMessagesRemoved(object sender, MessagesRemovedEventArgs args)
	{
		Guid guid = TypeGuidAttribute.FromObject((object)args.Category).Guid;
		if (guid == GUID_PRECOMPILEMESSAGECATEGORY)
		{
			MessageIndications.RemoveAll((MessageIndication p) => p.Precompile && args.Match(p.Message));
			InvalidateEditorControl();
		}
		else if (guid == GUID_COMPILEMESSAGECATEGORY)
		{
			MessageIndications.RemoveAll((MessageIndication p) => !p.Precompile && args.Match(p.Message));
			InvalidateEditorControl();
		}
	}

	private void OnMessagesCleared(IMessageCategory category)
	{
		Guid guid = TypeGuidAttribute.FromObject((object)category).Guid;
		if (guid == GUID_PRECOMPILEMESSAGECATEGORY)
		{
			MessageIndications.RemoveAll((MessageIndication p) => p.Precompile);
			InvalidateEditorControl();
		}
		else if (guid == GUID_COMPILEMESSAGECATEGORY)
		{
			MessageIndications.RemoveAll((MessageIndication p) => !p.Precompile);
			InvalidateEditorControl();
		}
	}

	public void SetUpdateLanguageModelRequired()
	{
		_requiresUpdateLanguageModel = true;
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
			IEditor[] editors = APEnvironment.Engine.EditorManager.GetEditors(SFCEditor.ProjectHandle, SFCEditor.ObjectGuid);
			foreach (IEditor val in editors)
			{
				APEnvironment.Engine.EditorManager.SaveEditor(val, true);
			}
			long ticks2 = DateTime.Now.Ticks;
			DuringUpdateLanguageModel = false;
			if (ticks2 - ticks > 1000000)
			{
				_updateLanguageModelTakesTooLong = true;
			}
		}
	}
}
