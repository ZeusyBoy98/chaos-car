const BASEURL = "https://snackapi.zeusyboy.com/api";

const id = localStorage.getItem("id") || crypto.randomUUID();
localStorage.setItem("id", id);
console.log(`User ID: ${id}`);

const yawElement = document.getElementById("yaw");
const pitchElement = document.getElementById("pitch");
const fireElement = document.getElementById("fire");
const versionElement = document.getElementById("version");
const ownerElement = document.getElementById("owner");
const expiresElement = document.getElementById("expires");

const lockButton = document.getElementById("lock");
const releaseButton = document.getElementById("release");

const responseElement = document.getElementById("response");

// const yawSlider = document.getElementById("yawSlider");
// const pitchSlider = document.getElementById("pitchSlider");

// const yawDisplay = document.getElementById("yawDisplay");
// const pitchDisplay = document.getElementById("pitchDisplay");

const forward = document.getElementById("forward");
const backward = document.getElementById("backward");
const left = document.getElementById("left");
const right = document.getElementById("right");

const fireButton = document.getElementById("fireButton");

// const cameraFeed = document.getElementById("cameraFeed");
// const cameraUrlInput = document.getElementById("cameraUrl");
// const cameraConnectButton = document.getElementById("cameraConnect");

let yaw = 0;
let pitch = 0;
let fire = false;
let version = 0;

let yawValue = 0;
let pitchValue = 0;

let owner = "";
let expires = "";

// let slidersInitialized = false;

// yawDisplay.innerHTML = yawSlider.value;
// pitchDisplay.innerHTML = pitchSlider.value;

// let cameraRetryTimer = null;

// function connectCamera() {
//   clearTimeout(cameraRetryTimer);

//   // The hosted HTTPS app cannot embed the ESP32's plain HTTP LAN stream.
//   // The ESP32 pushes frames to the API, and this endpoint relays them as MJPEG.
//   cameraFeed.src = `${BASEURL}/camera/stream?t=${Date.now()}`;
//   cameraFeed.classList.add("active");
// }

// cameraFeed.onerror = () => {
//   cameraFeed.classList.remove("active");
//   cameraFeed.removeAttribute("src");
//   // Retry so the feed comes back automatically if the ESP32 reboots.
//   clearTimeout(cameraRetryTimer);
//   cameraRetryTimer = setTimeout(connectCamera, 3000);
// };

// cameraConnectButton.onclick = () => {
//   connectCamera();
// };

// connectCamera();

async function getState() {
  const url = `${BASEURL}/state`;

  try {
    const response = await fetch(url);
    if (!response.ok) {
      throw new Error(`Error: ${response.status}`);
    }

    const data = await response.json();

    yaw = data.turret.yaw;
    pitch = data.turret.pitch;
    fire = data.turret.fire;
    version = data.turret.version;
    owner = data.lock.owner;
    expires = data.lock.expires;

    // if (!slidersInitialized) {
    //   yawSlider.value = yaw;
    //   pitchSlider.value = pitch;
    //   slidersInitialized = true;
    // }
  } catch (error) {
    console.error("Error:", error.message);
    responseElement.textContent = `Error: ${error.message}`;
  } finally {
    setTimeout(getState, 200);
  }

  pitchElement.textContent = `front-back: ${pitch}`;
    yawElement.textContent = `left-right: ${yaw}`;
  fireElement.textContent = `bash: ${fire}`;
  versionElement.textContent = `version: ${version}`;
  ownerElement.textContent = `owner: ${owner}`;
  expiresElement.textContent = `expires: ${expires}`;
}

async function lock() {
  const url = `${BASEURL}/lock`;

  const request = {
    user: `${id}`,
  };

  try {
    const response = await fetch(url, {
      method: "POST",
      headers: {
        contentType: "application/json",
      },
      body: JSON.stringify(request),
    });
    if (!response.ok) {
      throw new Error(`Error: ${response.status}`);
    }

    const data = await response.json();
    responseElement.textContent = `${JSON.stringify(data)}`;
    console.log(data);
  } catch (error) {
    console.error("Error:", error.message);
    responseElement.textContent = `Error: ${error.message}`;
  }
}

async function release() {
  const url = `${BASEURL}/lock`;

  const request = {
    user: `${id}`,
  };

  try {
    const response = await fetch(url + `?user=${id}`, {
      method: "DELETE",
      // headers: {
      //     contentType: 'application/json'
      // },
      // body: JSON.stringify(request)
    });
    if (!response.ok) {
      throw new Error(`Error: ${response.status}`);
    }

    const data = await response.json();
    responseElement.textContent = `${JSON.stringify(data)}`;
    console.log(data);
  } catch (error) {
    console.error("Error:", error.message);
    responseElement.textContent = `Error: ${error.message}`;
  }
}

async function changeState() {
  const url = `${BASEURL}/state`;

  const request = {
    user: `${id}`,
    yaw: yawValue,
    pitch: pitchValue,
  };

  try {
    const response = await fetch(url, {
      method: "PUT",
      headers: {
        contentType: "application/json",
      },
      body: JSON.stringify(request),
    });
    if (!response.ok) {
      throw new Error(`Error: ${response.status}`);
    }
    const data = await response.json();
    responseElement.textContent = `${JSON.stringify(data)}`;
  } catch (error) {
    console.error("Error:", error.message);
    responseElement.textContent = `Error: ${error.message}`;
  }
}

async function fireTurret() {
  const url = `${BASEURL}/fire`;

  const request = {
    user: `${id}`,
  };

  try {
    const response = await fetch(url, {
      method: "POST",
      headers: {
        contentType: "application/json",
      },
      body: JSON.stringify(request),
    });
    if (!response.ok) {
      throw new Error(`Error: ${response.status}`);
    }
    const data = await response.json();
    responseElement.textContent = `${JSON.stringify(data)}`;
  } catch (error) {
    console.error("Error:", error.message);
    responseElement.textContent = `Error: ${error.message}`;
  }
}

// yawSlider.oninput = () => {
//   // yawDisplay.innerHTML = yawSlider.value;
//   changeState();
// };

// pitchSlider.oninput = () => {
//   // pitchDisplay.innerHTML = pitchSlider.value;
//   changeState();
// };

function bindRemoteControl(button, axis, value) {
  let activePointerId = null;

  const applyValue = (nextValue) => {
    if (axis === "yaw") {
      yawValue = nextValue;
    } else {
      pitchValue = nextValue;
    }
    changeState();
  };

  const releaseControl = (event) => {
    if (activePointerId !== null && event.pointerId !== undefined && event.pointerId !== activePointerId) {
      return;
    }

    if (button.hasPointerCapture?.(activePointerId)) {
      button.releasePointerCapture(activePointerId);
    }

    applyValue(0);
    activePointerId = null;
  };

  button.addEventListener("pointerdown", (event) => {
    event.preventDefault();
    activePointerId = event.pointerId;
    button.setPointerCapture?.(event.pointerId);
    applyValue(value);
  });

  button.addEventListener("pointerup", releaseControl);
  button.addEventListener("pointercancel", releaseControl);
  button.addEventListener("pointerleave", (event) => {
    if (activePointerId !== null && event.pointerId === activePointerId) {
      releaseControl(event);
    }
  });

  button.addEventListener("click", (event) => {
    event.preventDefault();
  });
}

bindRemoteControl(forward, "pitch", 1);
bindRemoteControl(backward, "pitch", -1);
bindRemoteControl(left, "yaw", -1);
bindRemoteControl(right, "yaw", 1);

lockButton.onclick = () => {
  lock();
};

releaseButton.onclick = () => {
  release();
};

fireButton.onclick = () => {
  if (owner === id) {
    fireTurret();
  } else {
    responseElement.textContent =
      "You have not got ownership of the lock. Gain ownership before attempting to fire the turret.";
  }
};

getState();