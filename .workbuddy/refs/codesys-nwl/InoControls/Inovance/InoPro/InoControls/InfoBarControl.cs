using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class InfoBarControl : UserControl
{
	private WeakMulticastDelegate _ehHeaderClick;

	private IContainer components;

	private Control _contentControl;

	private Panel _headerPanel;

	private LinkLabel _headerPanelLabel;

	public Control ContentControl
	{
		get
		{
			return _contentControl;
		}
		set
		{
			_contentControl = value;
			base.Controls.Clear();
			if (value != null)
			{
				value.Dock = DockStyle.Fill;
				base.Controls.Add(value);
			}
			base.Controls.Add(_headerPanel);
		}
	}

	public bool HeaderClickable
	{
		get
		{
			return _headerPanelLabel.Enabled;
		}
		set
		{
			_headerPanelLabel.Enabled = value;
		}
	}

	public string HeaderText
	{
		get
		{
			return _headerPanelLabel.Text;
		}
		set
		{
			_headerPanelLabel.Text = value;
		}
	}

	public bool HeaderVisible
	{
		get
		{
			return _headerPanel.Visible;
		}
		set
		{
			_headerPanel.Visible = value;
		}
	}

	public event EventHandler HeaderClick
	{
		add
		{
			_ehHeaderClick = WeakMulticastDelegate.CombineUnique(_ehHeaderClick, value);
		}
		remove
		{
			_ehHeaderClick = WeakMulticastDelegate.Remove(_ehHeaderClick, value);
		}
	}

	public InfoBarControl()
	{
		InitializeComponent();
	}

	protected virtual void OnHeaderClick(EventArgs e)
	{
		if (_ehHeaderClick != null)
		{
			object[] args = new object[2] { this, e };
			_ehHeaderClick.Invoke(args);
		}
	}

	private void OnLinkClicked(object sender, LinkLabelLinkClickedEventArgs e)
	{
		OnHeaderClick(EventArgs.Empty);
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	private void InitializeComponent()
	{
		this._headerPanel = new System.Windows.Forms.Panel();
		this._headerPanelLabel = new System.Windows.Forms.LinkLabel();
		this._headerPanel.SuspendLayout();
		base.SuspendLayout();
		this._headerPanel.BackColor = System.Drawing.SystemColors.ControlDarkDark;
		this._headerPanel.BorderStyle = System.Windows.Forms.BorderStyle.FixedSingle;
		this._headerPanel.Controls.Add(this._headerPanelLabel);
		this._headerPanel.Dock = System.Windows.Forms.DockStyle.Top;
		this._headerPanel.ForeColor = System.Drawing.SystemColors.ControlText;
		this._headerPanel.Location = new System.Drawing.Point(0, 0);
		this._headerPanel.Name = "_headerPanel";
		this._headerPanel.Size = new System.Drawing.Size(320, 24);
		this._headerPanel.TabIndex = 0;
		this._headerPanelLabel.ActiveLinkColor = System.Drawing.SystemColors.HighlightText;
		this._headerPanelLabel.Anchor = System.Windows.Forms.AnchorStyles.Top | System.Windows.Forms.AnchorStyles.Bottom | System.Windows.Forms.AnchorStyles.Left | System.Windows.Forms.AnchorStyles.Right;
		this._headerPanelLabel.DisabledLinkColor = System.Drawing.SystemColors.HighlightText;
		this._headerPanelLabel.Font = new System.Drawing.Font("Tahoma", 8.25f, System.Drawing.FontStyle.Bold, System.Drawing.GraphicsUnit.Point, 0);
		this._headerPanelLabel.ForeColor = System.Drawing.SystemColors.HighlightText;
		this._headerPanelLabel.LinkBehavior = System.Windows.Forms.LinkBehavior.HoverUnderline;
		this._headerPanelLabel.LinkColor = System.Drawing.SystemColors.HighlightText;
		this._headerPanelLabel.Location = new System.Drawing.Point(16, 0);
		this._headerPanelLabel.Name = "_headerPanelLabel";
		this._headerPanelLabel.Size = new System.Drawing.Size(288, 24);
		this._headerPanelLabel.TabIndex = 1;
		this._headerPanelLabel.TabStop = true;
		this._headerPanelLabel.Text = "<Label>";
		this._headerPanelLabel.TextAlign = System.Drawing.ContentAlignment.MiddleLeft;
		this._headerPanelLabel.VisitedLinkColor = System.Drawing.SystemColors.HighlightText;
		this._headerPanelLabel.LinkClicked += new System.Windows.Forms.LinkLabelLinkClickedEventHandler(OnLinkClicked);
		base.Controls.Add(this._headerPanel);
		this.Font = new System.Drawing.Font("Tahoma", 8.25f, System.Drawing.FontStyle.Regular, System.Drawing.GraphicsUnit.Point, 0);
		base.Name = "InfoBarControl";
		base.Size = new System.Drawing.Size(320, 240);
		this._headerPanel.ResumeLayout(false);
		base.ResumeLayout(false);
	}
}
