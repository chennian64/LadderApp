using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Editor;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Renderer;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Renderer;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.ImagePool;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.PInvoke;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;

public sealed class AlarmTreeTableModel : AbstractTreeTableModel
{
	internal delegate void AlarmEventHandler(AlarmTreeTableNode node, int iRow, int iCol, object value);

	private IAlarmGroupObjectModel _alarmGroupObjectModel;

	private IAlarmGroupObjectEditorModelListener _alarmGroupObjectEditorModelListener;

	private AlarmClassTreeTableViewRenderer _alarmClassTreeTableViewRenderer;

	private static IImagePoolSearcher s_imagePoolSearcher;

	private static Dictionary<Type, string> s_MapIObservationTypeToIconName;

	private int _iRowCount;

	private bool _bExistAlarmClasses;

	private int _iProjectHandle;

	private Guid _gdAlarmGroupObject;

	private int _iLastSortedColumn = -1;

	private bool _bLastSortedAscending;

	private AlarmClassComboBoxTreeTableViewEditor _alarmClassEditor;

	internal ITextListAdapter TextListAdapter => _alarmGroupObjectModel.TextListAdapter;

	internal bool ExistAlarmClasses => _bExistAlarmClasses;

	internal int ProjectHandle => _iProjectHandle;

	internal Guid AlarmGroupObject => _gdAlarmGroupObject;

	internal int RowCount => base.UnderlyingModel.Sentinel.ChildCount;

	internal AlarmTreeTableNode[] Nodes
	{
		get
		{
			int childCount = base.UnderlyingModel.Sentinel.ChildCount;
			AlarmTreeTableNode[] array = new AlarmTreeTableNode[childCount];
			for (int i = 0; i < childCount; i++)
			{
				array[i] = (AlarmTreeTableNode)base.UnderlyingModel.Sentinel.GetChild(i);
			}
			return array;
		}
	}

	internal static IImagePoolSearcher ImagePoolSearcher
	{
		set
		{
			s_imagePoolSearcher = value;
		}
	}

	internal event AlarmEventHandler AlarmAdded;

	internal event AlarmEventHandler AlarmChanged;

	static AlarmTreeTableModel()
	{
		s_MapIObservationTypeToIconName = new Dictionary<Type, string>();
		s_MapIObservationTypeToIconName.Add(typeof(IDigitalObservation), "ObservationTypeDigitalSmall.ico");
		s_MapIObservationTypeToIconName.Add(typeof(IUpperLimitObservation), "ObservationTypeUpperLimitSmall.ico");
		s_MapIObservationTypeToIconName.Add(typeof(ILowerLimitObservation), "ObservationTypeLowerLimitSmall.ico");
		s_MapIObservationTypeToIconName.Add(typeof(IOutOfAreaObservation), "ObservationTypeOutOfAreaSmall.ico");
		s_MapIObservationTypeToIconName.Add(typeof(IForbiddenAreaObservation), "ObservationTypeForbiddenAreaSmall.ico");
		s_MapIObservationTypeToIconName.Add(typeof(IChangeObservation), "ObservationTypeChangeSmall.ico");
		s_MapIObservationTypeToIconName.Add(typeof(IEventObservation), "ObservationTypeEventSmall.ico");
		s_MapIObservationTypeToIconName.Add(typeof(UndefinedObservationType), "Problem.ico");
	}

	internal AlarmTreeTableModel(IObservationType[] possibleObservationTypes, IAlarmClassObject[] alarmClasses, IAlarm[] alarms, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener, int iProjectHandle, Guid applObjectGuid, Guid alarmGroupObjectGuid, IInputAssistantCategory[] deactivationInputAssistantCategories, IInputAssistantCategory[] deactivationIntelliSenseCategories, IInputAssistantCategory[] latchVarInputAssistantCategories, IInputAssistantCategory[] latchVarIntelliSenseCategories)
	{
		_iProjectHandle = iProjectHandle;
		_gdAlarmGroupObject = alarmGroupObjectGuid;
		_alarmGroupObjectModel = alarmGroupObjectModel;
		_alarmGroupObjectEditorModelListener = alarmGroupObjectEditorModelListener;
		base.UnderlyingModel.AddColumn(Strings.AlarmTableID_Title, HorizontalAlignment.Left, new MinimumWidthDisablingLabelTreeTableViewRenderer(60, alarmGroupObjectModel), TextBoxTreeTableViewEditor.TextBox, bEditable: true);
		List<IconComboBoxItem> list = new List<IconComboBoxItem>();
		for (int i = 0; i < possibleObservationTypes.Length; i++)
		{
			list.Add(new IconComboBoxItem(((IConfigurable)possibleObservationTypes[i]).Name, DetermineIcon(possibleObservationTypes[i]), possibleObservationTypes[i]));
		}
		base.UnderlyingModel.AddColumn(Strings.AlarmTableObservationType_Title, HorizontalAlignment.Left, new ObservationTypeTreeTableViewRenderer(150), new ObservationTypeComboBoxTreeTableViewEditor(list), bEditable: true);
		SingleLineIECTextEditorControlTreeTableViewEditor editor = new SingleLineIECTextEditorControlTreeTableViewEditor(iProjectHandle, applObjectGuid, latchVarInputAssistantCategories, latchVarIntelliSenseCategories, 180, IsNotEmpty, alarmGroupObjectEditorModelListener, this);
		base.UnderlyingModel.AddColumn(Strings.AlarmTableDetails_Title, HorizontalAlignment.Left, new DetailTreeTableViewRenderer(180, bDisabled: false, Strings.AddNewAlarmHint_Text), editor, bEditable: true);
		SingleLineIECTextEditorControlTreeTableViewEditor singleLineIECTextEditorControlTreeTableViewEditor = new SingleLineIECTextEditorControlTreeTableViewEditor(iProjectHandle, applObjectGuid, deactivationInputAssistantCategories, deactivationIntelliSenseCategories, 175, IsNotEmpty, alarmGroupObjectEditorModelListener, this);
		base.UnderlyingModel.AddColumn(Strings.AlarmTableDeactivation_Title, HorizontalAlignment.Left, singleLineIECTextEditorControlTreeTableViewEditor, singleLineIECTextEditorControlTreeTableViewEditor, bEditable: true);
		_bExistAlarmClasses = alarmClasses != null;
		list = new List<IconComboBoxItem>();
		_alarmClassEditor = new AlarmClassComboBoxTreeTableViewEditor(list);
		if (_bExistAlarmClasses)
		{
			SetAlarmClasses(alarmClasses);
		}
		_alarmClassTreeTableViewRenderer = new AlarmClassTreeTableViewRenderer(100, !_bExistAlarmClasses);
		base.UnderlyingModel.AddColumn(Strings.AlarmTableAlarmClass_Title, HorizontalAlignment.Left, _alarmClassTreeTableViewRenderer, _alarmClassEditor, bEditable: true);
		int countMessages = alarmGroupObjectModel.CountMessages;
		string stName = string.Format(Strings.AlarmTableMessage_Title, (1 == countMessages) ? string.Empty : "1");
		base.UnderlyingModel.AddColumn(stName, HorizontalAlignment.Left, new MessageTreeTableViewRenderer(100, alarmGroupObjectModel, bOptional: false), new MessageTreeTableViewEditor(), bEditable: true);
		if (1 < countMessages)
		{
			for (int j = 2; j <= countMessages; j++)
			{
				stName = string.Format(Strings.AlarmTableMessage_Title, j);
				base.UnderlyingModel.AddColumn(stName, HorizontalAlignment.Left, new MessageTreeTableViewRenderer(100, alarmGroupObjectModel, bOptional: true), new MessageTreeTableViewEditor(), bEditable: true);
			}
		}
		base.UnderlyingModel.AddColumn(Strings.AlarmTableMinPendingTime_Title, HorizontalAlignment.Left, new TimeTreeTableViewRenderer(100), TextBoxTreeTableViewEditor.TextBox, bEditable: true);
		singleLineIECTextEditorControlTreeTableViewEditor = new SingleLineIECTextEditorControlTreeTableViewEditor(iProjectHandle, applObjectGuid, latchVarInputAssistantCategories, latchVarIntelliSenseCategories, 100, IsNotEmpty, alarmGroupObjectEditorModelListener, this);
		base.UnderlyingModel.AddColumn(string.Format(Strings.AlarmTableLatchVar_Title, 1), HorizontalAlignment.Left, singleLineIECTextEditorControlTreeTableViewEditor, singleLineIECTextEditorControlTreeTableViewEditor, bEditable: true);
		base.UnderlyingModel.AddColumn(string.Format(Strings.AlarmTableLatchVar_Title, 2), HorizontalAlignment.Left, singleLineIECTextEditorControlTreeTableViewEditor, singleLineIECTextEditorControlTreeTableViewEditor, bEditable: true);
		int countLatchVariables = alarmGroupObjectModel.CountLatchVariables;
		if (2 < countLatchVariables)
		{
			for (int k = 3; k <= countLatchVariables; k++)
			{
				base.UnderlyingModel.AddColumn(string.Format(Strings.AlarmTableLatchVar_Title, k), HorizontalAlignment.Left, singleLineIECTextEditorControlTreeTableViewEditor, singleLineIECTextEditorControlTreeTableViewEditor, bEditable: true);
			}
		}
		base.UnderlyingModel.AddColumn(Strings.AlarmTableHigherPrioAlarm_Title, HorizontalAlignment.Left, new HigherPrioAlarmTreeTableViewRenderer(this, 150), new HigherPrioAlarmComboBoxTreeTableViewEditor(this), bEditable: true);
		_iRowCount = 0;
		if (alarms != null && alarms.Length != 0)
		{
			for (int l = 0; l < alarms.Length; l++)
			{
				AlarmTreeTableNode node = new AlarmTreeTableNode(alarms[l], this, _alarmGroupObjectEditorModelListener);
				base.UnderlyingModel.AddRootNode(node);
				_iRowCount++;
			}
		}
		EnsureEmptyNode();
	}

	internal void SetAlarmClasses(IAlarmClassObject[] alarmClasses)
	{
		_alarmClassEditor.SetAlarmClasses(alarmClasses);
		_bExistAlarmClasses = alarmClasses != null;
		if (_alarmClassTreeTableViewRenderer != null)
		{
			_alarmClassTreeTableViewRenderer.Disabled = !_bExistAlarmClasses;
		}
	}

	internal void SortByColumn(int iColumnIndex)
	{
		if (0 <= iColumnIndex)
		{
			if (_iLastSortedColumn == iColumnIndex)
			{
				_bLastSortedAscending = !_bLastSortedAscending;
			}
			else
			{
				_bLastSortedAscending = true;
			}
			base.UnderlyingModel.Sort(base.UnderlyingModel.Sentinel, bRecursive: false, new AlarmColumnComparer(iColumnIndex, _bLastSortedAscending));
			_iLastSortedColumn = iColumnIndex;
		}
	}

	internal void RestoreOrder(AlarmTreeTableNode[] nodes)
	{
		base.UnderlyingModel.Sort(base.UnderlyingModel.Sentinel, bRecursive: false, new AlarmSortingRestorer(nodes));
	}

	internal static Icon DetermineIcon(IObservationType observationType)
	{
		Icon result = null;
		string text = null;
		foreach (Type item in (IEnumerable<Type>)s_MapIObservationTypeToIconName.Keys)
		{
			if (null != item && item.IsAssignableFrom(((object)observationType).GetType()))
			{
				text = s_MapIObservationTypeToIconName[item];
				break;
			}
		}
		if (text != null)
		{
			result = APEnvironment.Engine.ResourceManager.GetIcon(typeof(AlarmTreeTableModel), "_3S.CoDeSys.AlarmConfigurationEditors.Resources." + text);
		}
		return result;
	}

	internal static Icon DetermineIcon(IDisplayOptions displayOptions)
	{
		Icon result = null;
		if (!string.IsNullOrEmpty(displayOptions.BitmapID))
		{
			IImagePoolObject val = s_imagePoolSearcher.SearchForImagePool(displayOptions.BitmapID);
			if (val != null)
			{
				string[] array = displayOptions.BitmapID.Split('.');
				Image imageFromID = val.GetImageFromID(array[array.Length - 1]);
				if (imageFromID != null)
				{
					result = MakeIcon(imageFromID, 16);
				}
			}
		}
		return result;
	}

	internal static Icon DetermineIcon(IAlarmClassObject alarmClass)
	{
		Icon icon = null;
		IDisplayOptions displayOptions = alarmClass.GetDisplayOptions((AlarmState)2);
		if (displayOptions != null)
		{
			icon = DetermineIcon(displayOptions);
		}
		if (icon == null)
		{
			icon = Utils.GetIcon("AlarmClassSmall");
		}
		return icon;
	}

	private static Icon MakeIcon(Image img, int iSize)
	{
		Icon result = null;
		using (Bitmap bitmap = new Bitmap(iSize, iSize))
		{
			using (Graphics graphics = Graphics.FromImage(bitmap))
			{
				int y;
				int x = (y = 0);
				int height;
				int width = (height = iSize);
				graphics.InterpolationMode = InterpolationMode.HighQualityBicubic;
				graphics.DrawImage(img, x, y, width, height);
				graphics.Flush();
			}
			IntPtr hicon = bitmap.GetHicon();
			if (IntPtr.Zero != hicon)
			{
				Icon icon = Icon.FromHandle(hicon);
				result = (Icon)icon.Clone();
				User32.DestroyIcon(hicon);
				icon.Dispose();
			}
		}
		return result;
	}

	internal void EnsureEmptyNode()
	{
		bool flag = true;
		ITreeTableNode sentinel = base.Sentinel;
		int childCount = sentinel.ChildCount;
		if (0 < childCount)
		{
			flag = !(sentinel.GetChild(childCount - 1) as AlarmTreeTableNode).IsEmpty;
		}
		if (flag)
		{
			AlarmTreeTableNode node = new AlarmTreeTableNode(this, _alarmGroupObjectEditorModelListener);
			base.UnderlyingModel.AddRootNode(node);
			_iRowCount++;
		}
	}

	internal void DeleteRow(int iIndex)
	{
		base.UnderlyingModel.RemoveRootNode(iIndex);
		_iRowCount--;
	}

	internal void InsertRow(AlarmTreeTableNode node, int iIndex)
	{
		if (0 <= iIndex && iIndex < _iRowCount)
		{
			base.UnderlyingModel.InsertRootNode(iIndex, node);
			_iRowCount++;
		}
		else if (iIndex == _iRowCount)
		{
			base.UnderlyingModel.AddRootNode(node);
			_iRowCount++;
		}
	}

	internal void RaiseChanged(AlarmTreeTableNode node)
	{
		base.RaiseChanged(new TreeTableModelEventArgs(base.Sentinel, base.Sentinel.GetIndex(node), node));
	}

	internal void RaiseAlarmAdded(AlarmTreeTableNode node, int iRow, int iCol, object value)
	{
		if (this.AlarmAdded != null)
		{
			this.AlarmAdded(node, iRow, iCol, value);
		}
		EnsureEmptyNode();
	}

	internal void RaiseAlarmChanged(AlarmTreeTableNode node, int iRow, int iCol, object value)
	{
		if (this.AlarmChanged != null)
		{
			this.AlarmChanged(node, iRow, iCol, value);
		}
	}

	private bool IsNotEmpty(TreeTableViewNode node)
	{
		bool result = true;
		if (1 < node.CellValues.Count)
		{
			result = node.CellValues[1] is IObservationType;
		}
		return result;
	}
}
