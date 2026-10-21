using System;
using System.Drawing;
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

internal sealed class AlarmGroupDiffContentProvider : AbstractDiffContentProvider
{
	internal AlarmGroupDiffContentProvider(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid)
		: base(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid)
	{
	}

	protected override IDiffGenericNode GetTree(int projectHandle, Guid objectGuid)
	{
		//IL_0024: Unknown result type (might be due to invalid IL or missing references)
		//IL_002a: Expected O, but got Unknown
		IImagePoolSearcher obj = APEnvironment.CreateImagePoolSearcher();
		obj.Initialize(projectHandle, objectGuid, true);
		AlarmTreeTableModel.ImagePoolSearcher = obj;
		IAlarmGroupObject val = (IAlarmGroupObject)((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(projectHandle, objectGuid).Object;
		InvisibleRootDiffNode invisibleRootDiffNode = new InvisibleRootDiffNode();
		TitledDiffNode titledDiffNode = new TitledDiffNode(Strings.CompareTextlist_Text, Utils.GetIcon("TextListSmall"));
		invisibleRootDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		EditableDiffNode node = new ObjectEditableDiffNode(val.TextList, ConfigurationEntry.TextList);
		titledDiffNode.AddChild((IDiffGenericNode)(object)node);
		titledDiffNode = new TitledDiffNode(Strings.CompareArchiving_Text, Utils.GetIcon("AlarmStorageSmall"));
		invisibleRootDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		IAlarmStorageObject alarmStorage = val.GetAlarmStorage(projectHandle);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new ObjectEditableDiffNode(alarmStorage, ConfigurationEntry.AlarmGroupAlarmStorage));
		titledDiffNode = new TitledDiffNode(Strings.DiffviewDeactivation_Text, Utils.GetIcon("StopSmall"));
		invisibleRootDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(val.Deactivation, ConfigurationEntry.AlarmGroupDeactivation));
		AlarmsDiffNode alarmsDiffNode = new AlarmsDiffNode();
		invisibleRootDiffNode.AddChild((IDiffGenericNode)(object)alarmsDiffNode);
		IAlarm[] alarms = val.Alarms;
		if (alarms != null)
		{
			for (int i = 0; i < alarms.Length; i++)
			{
				IAlarmAssignmentDescription alarmAssignmentDescription = AssignmentDescriptionFactory.Instance.CreateAlarmAssignmentDescription(i);
				AlarmDiffNode alarmDiffNode = new AlarmDiffNode(i, alarms[i]);
				alarmDiffNode.AddAttribute(NodeUtilities.ATTRIBUTE_SUPPORTS_INSERT_OR_DELETE);
				alarmsDiffNode.AddChild((IDiffGenericNode)(object)alarmDiffNode);
				titledDiffNode = new TitledDiffNode(Strings.CompareAlarmID_Text, Utils.GetIcon("IDSmall"));
				alarmDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
				titledDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(alarms[i].ID, ConfigurationEntry.AlarmID, alarmAssignmentDescription));
				AlarmObservationTypeDiffNode alarmObservationTypeDiffNode = new AlarmObservationTypeDiffNode(alarms[i].ObservationType, alarmAssignmentDescription);
				alarmDiffNode.AddChild((IDiffGenericNode)(object)alarmObservationTypeDiffNode);
				titledDiffNode = new TitledDiffNode(((IConfigurable)alarms[i].ObservationType).Name, AlarmTreeTableModel.DetermineIcon(alarms[i].ObservationType));
				alarmObservationTypeDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
				TreeBuilderFactory.Instance.CreateInstance(alarms[i].ObservationType)?.AddChildNodes(titledDiffNode, alarmAssignmentDescription, null);
				titledDiffNode = new TitledDiffNode(Strings.CompareDeactivation_Text, Utils.GetIcon("StopSmall"));
				alarmDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
				titledDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(alarms[i].Deactivation, ConfigurationEntry.AlarmDeactivation, alarmAssignmentDescription));
				Icon icon = null;
				IAlarmClassObject alarmClass = alarms[i].GetAlarmClass(projectHandle);
				titledDiffNode = new TitledDiffNode(icon: (alarmClass != null) ? AlarmTreeTableModel.DetermineIcon(alarmClass) : Utils.GetIcon("AlarmClassSmall"), stTitle: Strings.CompareAlarmClass_Text);
				alarmDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
				titledDiffNode.AddChild((IDiffGenericNode)(object)new ObjectEditableDiffNode(alarmClass, ConfigurationEntry.AlarmAlarmClass, alarmAssignmentDescription));
				IAlarm obj2 = alarms[i];
				IAlarm3 val2 = (IAlarm3)(object)((obj2 is IAlarm3) ? obj2 : null);
				if (val2 != null)
				{
					for (int j = 2; j <= val2.CountMessages; j++)
					{
						titledDiffNode = new TitledDiffNode(string.Format(Strings.CompareAdditionalMessageID_Text, j), Utils.GetIcon("TextListSmall"));
						alarmDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
						titledDiffNode.AddChild((IDiffGenericNode)(object)new NonEditableDiffNode(val2.GetMessageID(j)));
					}
				}
				titledDiffNode = new TitledDiffNode(Strings.CompareAlarmMinPendingTime_Text, Utils.GetIcon("TimeSmall"));
				alarmDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
				titledDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(alarms[i].MinPendingTime, ConfigurationEntry.MinPendingTime, alarmAssignmentDescription));
				Icon icon3 = Utils.GetIcon("VarSmall");
				titledDiffNode = new TitledDiffNode(string.Format(Strings.CompareAlarmLatchVar_Text, 1), icon3);
				alarmDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
				titledDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(alarms[i].LatchVariable1, ConfigurationEntry.LatchVar1, alarmAssignmentDescription));
				titledDiffNode = new TitledDiffNode(string.Format(Strings.CompareAlarmLatchVar_Text, 2), icon3);
				alarmDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
				titledDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(alarms[i].LatchVariable2, ConfigurationEntry.LatchVar2, alarmAssignmentDescription));
				if (val2 != null)
				{
					for (int k = 3; k <= val2.CountLatchVariables; k++)
					{
						ILatchVariableAssignmentDescription assignmentDescription = AssignmentDescriptionFactory.Instance.CreateLatchVariableAssignmentDescription(i, k);
						AdditionalLatchVariableDiffNode additionalLatchVariableDiffNode = new AdditionalLatchVariableDiffNode(k, icon3);
						alarmDiffNode.AddChild((IDiffGenericNode)(object)additionalLatchVariableDiffNode);
						ConfigurationEntry eConfigurationEntry = (ConfigurationEntry)(1000 + k);
						additionalLatchVariableDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(val2.GetLatchVariable(k), eConfigurationEntry, assignmentDescription));
					}
				}
				titledDiffNode = new TitledDiffNode(Strings.CompareAlarmHigherPrioAlarm_Text, Utils.GetIcon("HigherPrioAlarmSmall"));
				alarmDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
				string higherPrioAlarm = alarms[i].HigherPrioAlarm;
				Icon icon4 = null;
				IAlarm val3 = null;
				if (!string.IsNullOrEmpty(higherPrioAlarm))
				{
					bool flag = false;
					int num = 0;
					while (num < alarms.Length && !flag)
					{
						if (higherPrioAlarm.Equals(alarms[num].ID))
						{
							flag = true;
						}
						else
						{
							num++;
						}
					}
					if (flag)
					{
						val3 = alarms[num];
						icon4 = AlarmTreeTableModel.DetermineIcon(val3.ObservationType);
					}
				}
				titledDiffNode.AddChild((IDiffGenericNode)(object)new HigherPrioAlarmEditableDiffNode(val3, ConfigurationEntry.HigherPrioAlarm, alarmAssignmentDescription, icon4));
			}
		}
		return (IDiffGenericNode)(object)invisibleRootDiffNode;
	}
}
