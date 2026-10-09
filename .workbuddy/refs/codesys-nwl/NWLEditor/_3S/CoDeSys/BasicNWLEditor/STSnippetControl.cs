#define DEBUG
using System;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.Reflection;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.NWLEditor;
using _3S.CoDeSys.OnlineUI;
using _3S.CoDeSys.ProjectLocalization;
using _3S.CoDeSys.STObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.BasicNWLEditor;

public class STSnippetControl : UserControl
{
	private IIECTextEditor _iecEd;

	private STSnippetEditor _editor;

	private static readonly ITextDocumentProvider TEXT_DOCUMENT_PROVIDER = (ITextDocumentProvider)(object)new STSnippetTextDocumentProvider();

	private IContainer components;

	internal IIECTextEditor Editor => _iecEd;

	internal new Size PreferredSize
	{
		get
		{
			if (_iecEd != null && ((IView)_iecEd).Control != null)
			{
				return ((IView)_iecEd).Control.Size;
			}
			return Size.Empty;
		}
	}

	public string STContent => _editor.Implementation.TextDocument.Text;

	public new event EventHandler<EventArgs> TextChanged;

	public new event EventHandler<KeyEventArgs> KeyDown;

	public new event EventHandler<KeyEventArgs> KeyUp;

	public STSnippetControl(Guid guidObject, ISTImplementationObject implObj, IUniqueIdGenerator idGenerator, bool bLocalizationActive)
	{
		//IL_0178: Unknown result type (might be due to invalid IL or missing references)
		//IL_006f: Unknown result type (might be due to invalid IL or missing references)
		//IL_008b: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a7: Unknown result type (might be due to invalid IL or missing references)
		if (_iecEd == null)
		{
			_editor = new STSnippetEditor(guidObject, implObj, idGenerator);
			IIECTextEditor val = APEnvironment.CreateIECTextEditor();
			Debug.Assert(val != null);
			val.Initialize((IEditor)(object)_editor, (Icon)null, (Icon)null, TEXT_DOCUMENT_PROVIDER, (MonitoringMode)1, true);
			_editor.Initialize(val);
			_iecEd = val;
			((IEditor)val).Reload();
			if (_iecEd is IIECTextEditor7)
			{
				((IIECTextEditor7)_iecEd).TextChanged += OnTextChanged;
				((IIECTextEditor7)_iecEd).KeyUp += OnSTSnippetControlKeyUp;
				((IIECTextEditor7)_iecEd).KeyDown += OnSTSnippetControlKeyDown;
			}
		}
		InitializeComponent();
		((IView)_iecEd).Control.Dock = DockStyle.Fill;
		((IView)_iecEd).Control.SetBounds(20, 0, ((IView)_iecEd).Control.Bounds.Width, ((IView)_iecEd).Control.Bounds.Height);
		((IView)_iecEd).Control.Padding = new Padding(1);
		((IView)_iecEd).Control.BackColor = Color.Black;
		base.Controls.Add(((IView)_iecEd).Control);
		PerformLayout();
		AutoScroll = true;
		if (Editor is ILocalizableEditor)
		{
			((ILocalizableEditor)Editor).SetLocalizedObject(_editor.GetObjectToRead(), bLocalizationActive);
		}
	}

	internal new void Focus()
	{
		if (_iecEd != null && ((IView)_iecEd).Control.Controls[0] is SynEdControl)
		{
			((SynEdControl)((IView)_iecEd).Control.Controls[0]).TextArea.Focus();
		}
		else
		{
			base.Focus();
		}
	}

	public void SetOnlineState(OnlineState onlineState)
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0039: Unknown result type (might be due to invalid IL or missing references)
		if (_iecEd is IHasOnlineMode)
		{
			((IHasOnlineMode)_iecEd).OnlineState = onlineState;
			if (onlineState.InstancePath != null && _iecEd is IIECTextEditor2)
			{
				((IIECTextEditor2)_iecEd).ReadOnly = true;
			}
		}
	}

	public bool IsEventHandlerRegistered(Delegate prospectiveHandler)
	{
		EventInfo[] array = GetType().GetEvents(BindingFlags.DeclaredOnly | BindingFlags.Instance | BindingFlags.Public);
		if (array != null && array.Length != 0)
		{
			EventInfo[] array2 = array;
			foreach (EventInfo eventInfo in array2)
			{
				FieldInfo field = GetType().GetField(eventInfo.Name, BindingFlags.Instance | BindingFlags.Static | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.FlattenHierarchy);
				if (!(field != null))
				{
					continue;
				}
				Delegate @delegate = (Delegate)field.GetValue(this);
				if ((object)@delegate == null)
				{
					continue;
				}
				Delegate[] invocationList = @delegate.GetInvocationList();
				for (int j = 0; j < invocationList.Length; j++)
				{
					if (invocationList[j] == prospectiveHandler)
					{
						return true;
					}
				}
			}
		}
		return false;
	}

	private void OnSTSnippetControlKeyDown(object sender, KeyEventArgs e)
	{
		OnKeyDown(sender, e);
	}

	private void OnSTSnippetControlKeyUp(object sender, KeyEventArgs e)
	{
		OnKeyUp(sender, e);
	}

	private void OnKeyDown(object sender, KeyEventArgs e)
	{
		if (this.KeyDown != null)
		{
			this.KeyDown(this, e);
		}
	}

	private void OnKeyUp(object sender, KeyEventArgs e)
	{
		if (this.KeyUp != null)
		{
			this.KeyUp(this, e);
		}
	}

	private void OnTextChanged(object sender, EventArgs e)
	{
		if (this.TextChanged != null)
		{
			this.TextChanged(this, e);
		}
	}

	internal void Select(int nSelectionStart, int nSelectionLength)
	{
		if (_iecEd != null && _editor != null)
		{
			int num = _editor.Implementation.TextDocument.FindLineByOffset(nSelectionStart);
			long lineId = _editor.Implementation.TextDocument.GetLineId(num);
			int lineStartOffset = _editor.Implementation.TextDocument.GetLineStartOffset(num);
			short result = -1;
			if (short.TryParse((nSelectionStart - lineStartOffset).ToString(), out result))
			{
				long num2 = PositionHelper.CombinePosition(lineId, result);
				((IEditorView)_iecEd).Select(num2, nSelectionLength);
			}
		}
	}

	internal int GetLineByOffset(int nOffset)
	{
		if (_editor != null)
		{
			return _editor.Implementation.TextDocument.FindLineByOffset(nOffset);
		}
		return -1;
	}

	internal short GetLineOffsetByLine(int nLine, short nOffset)
	{
		if (_editor != null)
		{
			int lineStartOffset = _editor.Implementation.TextDocument.GetLineStartOffset(nLine);
			short result = -1;
			short.TryParse((nOffset - lineStartOffset).ToString(), out result);
			return result;
		}
		return -1;
	}

	internal void UpdateImplementation(ISTImplementationObject implObj)
	{
		if (_editor != null)
		{
			_editor.UpdateImplementation(implObj);
			((IEditor)_iecEd).Reload();
		}
	}

	protected override void Dispose(bool disposing)
	{
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		//IL_0045: Unknown result type (might be due to invalid IL or missing references)
		//IL_0061: Unknown result type (might be due to invalid IL or missing references)
		if (disposing && components != null)
		{
			components.Dispose();
		}
		if (_iecEd is IIECTextEditor7)
		{
			((IIECTextEditor7)_iecEd).TextChanged -= OnTextChanged;
			((IIECTextEditor7)_iecEd).KeyUp -= OnSTSnippetControlKeyUp;
			((IIECTextEditor7)_iecEd).KeyDown -= OnSTSnippetControlKeyDown;
		}
		base.Dispose(disposing);
	}

	private void InitializeComponent()
	{
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.BasicNWLEditor.STSnippetControl));
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		this.BackColor = System.Drawing.SystemColors.Control;
		base.Name = "STSnippetControl";
		base.ResumeLayout(false);
	}
}
