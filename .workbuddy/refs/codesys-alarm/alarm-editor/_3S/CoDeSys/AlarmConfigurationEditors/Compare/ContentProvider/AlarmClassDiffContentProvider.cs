using System;
using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.TreeBuilder;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ImagePool;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.ContentProvider;

internal sealed class AlarmClassDiffContentProvider : AbstractDiffContentProvider
{
	internal AlarmClassDiffContentProvider(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid)
		: base(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid)
	{
	}

	protected override IDiffGenericNode GetTree(int projectHandle, Guid objectGuid)
	{
		//IL_0024: Unknown result type (might be due to invalid IL or missing references)
		//IL_002a: Expected O, but got Unknown
		//IL_009e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0376: Unknown result type (might be due to invalid IL or missing references)
		//IL_0171: Unknown result type (might be due to invalid IL or missing references)
		//IL_017a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0184: Unknown result type (might be due to invalid IL or missing references)
		//IL_0186: Invalid comparison between I4 and Unknown
		//IL_018b: Unknown result type (might be due to invalid IL or missing references)
		//IL_01a6: Unknown result type (might be due to invalid IL or missing references)
		IImagePoolSearcher obj = APEnvironment.CreateImagePoolSearcher();
		obj.Initialize(projectHandle, objectGuid, true);
		AlarmTreeTableModel.ImagePoolSearcher = obj;
		IAlarmClassObject val = (IAlarmClassObject)((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(projectHandle, objectGuid).Object;
		InvisibleRootDiffNode invisibleRootDiffNode = new InvisibleRootDiffNode();
		TitledDiffNode titledDiffNode = new TitledDiffNode(Strings.CompareAlarmClassPriority_Text, null);
		invisibleRootDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		EditableDiffNode node = new EditableDiffNode(val.Priority, ConfigurationEntry.AlarmClassPriority);
		titledDiffNode.AddChild((IDiffGenericNode)(object)node);
		titledDiffNode = new TitledDiffNode(Strings.CompareAlarmClassArchiving_Text, Utils.GetIcon("AlarmStorageSmall"));
		invisibleRootDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new BoolEditableDiffNode(val.Archiving, ConfigurationEntry.AlarmClassArchiving));
		titledDiffNode = new TitledDiffNode(Strings.CompareAlarmClassAcknowledgmentMethod_Text, null);
		invisibleRootDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		EditableDiffNode editableDiffNode = new EditableDiffNode(val.AcknowledgeMethod, ConfigurationEntry.AlarmClassAcknowledgeMethod);
		editableDiffNode.AddAttribute(NodeUtilities.ATTRIBUTE_ACKNOWLEDGE_METHOD);
		titledDiffNode.AddChild((IDiffGenericNode)(object)editableDiffNode);
		titledDiffNode = new TitledDiffNode(Strings.CompareAlarmClassAcknowledgeSeparately_Text, null);
		invisibleRootDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new BoolEditableDiffNode(val.AcknowledgeSeparately, ConfigurationEntry.AlarmClassAcknowledgeSeparately));
		AlarmNotificationActionsDiffNode alarmNotificationActionsDiffNode = new AlarmNotificationActionsDiffNode();
		invisibleRootDiffNode.AddChild((IDiffGenericNode)(object)alarmNotificationActionsDiffNode);
		IAlarmNotificationAction[] notificationActions = val.NotificationActions;
		if (notificationActions != null)
		{
			for (int i = 0; i < notificationActions.Length; i++)
			{
				INotificationActionAssignmentDescription notificationActionAssignmentDescription = AssignmentDescriptionFactory.Instance.CreateNotificationActionAssignmentDescription(i);
				AlarmNotificationActionDiffNode alarmNotificationActionDiffNode = new AlarmNotificationActionDiffNode(i, notificationActions[i]);
				alarmNotificationActionDiffNode.AddAttribute(NodeUtilities.ATTRIBUTE_SUPPORTS_INSERT_OR_DELETE);
				alarmNotificationActionsDiffNode.AddChild((IDiffGenericNode)(object)alarmNotificationActionDiffNode);
				TitledDiffNode titledDiffNode2 = new TitledDiffNode(Strings.CompareAlarmClassExecutedDuring_Text, null);
				alarmNotificationActionDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode2);
				AlarmStateTransition[] transitions = notificationActions[i].StateGraph.Transitions;
				foreach (AlarmStateTransition val2 in transitions)
				{
					IAlarmStateTransitionAssignmentDescription assignmentDescription = AssignmentDescriptionFactory.Instance.CreateAlarmStateTransitionAssignmentDescription(i, val2);
					bool num = 1 != (int)val2;
					titledDiffNode = new TitledDiffNode(Utils.GetAlarmStateTransitionName(val2), null);
					titledDiffNode2.AddChild((IDiffGenericNode)(object)titledDiffNode);
					BoolEditableDiffNode boolEditableDiffNode = new BoolEditableDiffNode(notificationActions[i].IsRelevantTransition(val2), ConfigurationEntry.RelevantTransition, assignmentDescription);
					titledDiffNode.AddChild((IDiffGenericNode)(object)boolEditableDiffNode);
					if (num)
					{
						titledDiffNode.AddAttribute(NodeUtilities.ATTRIBUTE_RELEVANT_TRANSITION);
						boolEditableDiffNode.AddAttribute(NodeUtilities.ATTRIBUTE_RELEVANT_TRANSITION);
					}
				}
				titledDiffNode = new TitledDiffNode(Strings.CompareDeactivation_Text, Utils.GetIcon("StopSmall"));
				alarmNotificationActionDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
				titledDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(notificationActions[i].Deactivation, ConfigurationEntry.NotificationActionDeactivation, notificationActionAssignmentDescription));
				AlarmNotifiableTypeDiffNode alarmNotifiableTypeDiffNode = new AlarmNotifiableTypeDiffNode(notificationActions[i].Executable, notificationActionAssignmentDescription);
				alarmNotificationActionDiffNode.AddChild((IDiffGenericNode)(object)alarmNotifiableTypeDiffNode);
				TreeBuilderFactory.Instance.CreateInstance(notificationActions[i].Executable)?.AddChildNodes(alarmNotifiableTypeDiffNode, notificationActionAssignmentDescription, null);
			}
		}
		DisplayOptionsDiffNode displayOptionsDiffNode = new DisplayOptionsDiffNode();
		invisibleRootDiffNode.AddChild((IDiffGenericNode)(object)displayOptionsDiffNode);
		AlarmState[] array = (AlarmState[])(object)new AlarmState[3]
		{
			(AlarmState)2,
			(AlarmState)4,
			(AlarmState)3
		};
		for (int k = 0; k < array.Length; k++)
		{
			IDisplayOptions displayOptions = val.GetDisplayOptions(array[k]);
			if (displayOptions != null)
			{
				IAlarmStateAssignmentDescription assignmentDescription2 = AssignmentDescriptionFactory.Instance.CreateAlarmStateAssignmentDescription(array[k]);
				DisplayOptionDiffNode displayOptionDiffNode = new DisplayOptionDiffNode(array[k], displayOptions);
				displayOptionDiffNode.AddAttribute(NodeUtilities.ATTRIBUTE_SUPPORTS_INSERT_OR_DELETE);
				displayOptionsDiffNode.AddChild((IDiffGenericNode)(object)displayOptionDiffNode);
				TitledDiffNode titledDiffNode3 = new TitledDiffNode(Strings.CompareDisplayOptionsFont_Text, null);
				displayOptionDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode3);
				titledDiffNode = new TitledDiffNode(Strings.CompareDisplayOptionsFontName_Text, null);
				titledDiffNode3.AddChild((IDiffGenericNode)(object)titledDiffNode);
				titledDiffNode.AddChild((IDiffGenericNode)(object)new NullableValueEditableDiffNode(displayOptions.FontName, displayOptions.FontName, ConfigurationEntry.FontName, assignmentDescription2));
				titledDiffNode = new TitledDiffNode(Strings.CompareDisplayOptionsFontSize_Text, null);
				titledDiffNode3.AddChild((IDiffGenericNode)(object)titledDiffNode);
				titledDiffNode.AddChild((IDiffGenericNode)(object)new NullableValueEditableDiffNode(displayOptions.FontSize, displayOptions.FontName, ConfigurationEntry.FontSize, assignmentDescription2));
				titledDiffNode = new TitledDiffNode(Strings.CompareDisplayOptionsFontStyle_Text, null);
				titledDiffNode3.AddChild((IDiffGenericNode)(object)titledDiffNode);
				titledDiffNode.AddChild((IDiffGenericNode)(object)new NullableValueEditableDiffNode(displayOptions.Style, displayOptions.FontName, ConfigurationEntry.FontStyle, assignmentDescription2));
				titledDiffNode = new TitledDiffNode(Strings.CompareDisplayOptionsFontColor_Text, null);
				titledDiffNode3.AddChild((IDiffGenericNode)(object)titledDiffNode);
				titledDiffNode.AddChild((IDiffGenericNode)(object)new NullableValueEditableDiffNode(displayOptions.FontColor, displayOptions.FontName, ConfigurationEntry.FontColor, assignmentDescription2, NullableColorEditableDiffNode.MakeCompletelyFilledIcon(displayOptions.FontColor, 16)));
				titledDiffNode = new TitledDiffNode(Strings.CompareDisplayOptionsBackgroundColor_Text, null);
				displayOptionDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
				_ = displayOptions.BackgroundColor;
				titledDiffNode.AddChild((IDiffGenericNode)(object)new NullableColorEditableDiffNode(displayOptions.BackgroundColor, ConfigurationEntry.BackgroundColor, assignmentDescription2));
				TitledDiffNode titledDiffNode4 = new TitledDiffNode(Strings.CompareDisplayOptionsBitmap_Text, null);
				displayOptionDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode4);
				titledDiffNode = new TitledDiffNode(Strings.CompareDisplayOptionsBitmapID_Text, null);
				titledDiffNode4.AddChild((IDiffGenericNode)(object)titledDiffNode);
				titledDiffNode.AddChild((IDiffGenericNode)(object)new NullableValueEditableDiffNode(displayOptions.BitmapID, displayOptions.BitmapID, ConfigurationEntry.BitmapID, assignmentDescription2, AlarmTreeTableModel.DetermineIcon(displayOptions)));
				titledDiffNode = new TitledDiffNode(Strings.CompareDisplayOptionsBitmapTransparent_Text, null);
				titledDiffNode4.AddChild((IDiffGenericNode)(object)titledDiffNode);
				titledDiffNode.AddChild((IDiffGenericNode)(object)new BoolEditableDiffNode(displayOptions.Transparent, string.IsNullOrEmpty(displayOptions.BitmapID) ? null : displayOptions.BitmapID, ConfigurationEntry.Transparent, assignmentDescription2));
				titledDiffNode = new TitledDiffNode(Strings.CompareDisplayOptionsBitmapTransparentColor_Text, null);
				titledDiffNode4.AddChild((IDiffGenericNode)(object)titledDiffNode);
				titledDiffNode.AddChild((IDiffGenericNode)(object)new NullableColorEditableDiffNode(displayOptions.TransparentColor, ConfigurationEntry.TransparentColor, assignmentDescription2));
			}
		}
		return (IDiffGenericNode)(object)invisibleRootDiffNode;
	}

	public override bool CanAcceptSingle(IDiffGenericNodePair selection)
	{
		//IL_0050: Unknown result type (might be due to invalid IL or missing references)
		if (selection.Left == null && selection.Right == null)
		{
			return false;
		}
		GetFirstNode(selection);
		if (selection.Left == null)
		{
			return base.CanAcceptSingle(selection);
		}
		if (selection.Right == null)
		{
			return base.CanAcceptSingle(selection);
		}
		if (selection.Left is IDiffGenericNodeWithAttribute && ((IDiffGenericNodeWithAttribute)selection.Left).HasAttribute(NodeUtilities.ATTRIBUTE_RELEVANT_TRANSITION))
		{
			IEnumerable<IDiffGenericNodePair> enumerable = base.ParentViewer.FindNodes(NodeUtilities.ATTRIBUTE_ACKNOWLEDGE_METHOD);
			if (enumerable != null)
			{
				foreach (IDiffGenericNodePair item in enumerable)
				{
					IDiffGenericNode left = item.Left;
					IDiffGenericNodeWithSimpleValue val = (IDiffGenericNodeWithSimpleValue)(object)((left is IDiffGenericNodeWithSimpleValue) ? left : null);
					IDiffGenericNode right = item.Right;
					IDiffGenericNodeWithSimpleValue val2 = (IDiffGenericNodeWithSimpleValue)(object)((right is IDiffGenericNodeWithSimpleValue) ? right : null);
					if (val != null && val2 != null)
					{
						return val.Value.Equals(val2.Value);
					}
				}
			}
		}
		return base.CanAcceptSingle(selection);
	}
}
